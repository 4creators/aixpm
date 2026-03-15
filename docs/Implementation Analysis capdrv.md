# Implementation Analysis: capdrv (Windows Kernel-Mode WDDM Driver)

This document provides a highly detailed, method-by-method analysis for implementing the `capdrv` component. Because the architecture requires direct sharing of VRAM between Windows and a WSL2 guest using Hyper-V paravirtualization, a standard User-Mode Indirect Display Driver (IddCx) is insufficient. We must implement a **WDDM Kernel-Mode Display Only Driver (KMDOD)** or full Miniport.

## File Structure Strategy
To maintain modularity, the driver is split into four logical domains:
1.  **`driver.c`**: Standard WDM entry points and driver lifecycle.
2.  **`wddm_miniport.c`**: Core WDDM callbacks (Device creation, EDID, Allocations).
3.  **`vmbus_server.c`**: Hyper-V KMCL logic to bridge Windows to WSL2.
4.  **`gpu_shared_mem.c`**: Logic for extracting `GpuVisible` allocations into cross-partition NT Handles.

---

## 1. `driver.c` - Driver Initialization

In a WDDM driver, the entry point initializes the DirectX Graphics Kernel framework rather than standard KMDF framework.

### `DriverEntry`
*   **Signature:** `NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)`
*   **Role:** The absolute entry point of the driver.
*   **Logic:**
    1.  Zero out a `DRIVER_INITIALIZATION_DATA` structure.
    2.  Set `Version` to `DXGKDDI_INTERFACE_VERSION_WDDM2_0` (minimum required for modern GPU-PV features).
    3.  Populate the struct with pointers to our custom `DxgkDdi*` callback functions.
    4.  Call `DxgkInitialize(DriverObject, RegistryPath, &DriverInitData)`.
    5.  Initialize global state for the VMBus server (but defer channel creation).

### `DriverUnload`
*   **Signature:** `VOID DriverUnload(PDRIVER_OBJECT DriverObject)`
*   **Role:** Cleanup when the driver is unloaded.
*   **Logic:**
    1.  Gracefully tear down and disable all VMBus channels.
    2.  Free global memory allocations.
    3.  Call `DxgkUnInitialize` to deregister from the DirectX kernel.

---

## 2. `wddm_miniport.c` - Device and Display Setup

This file contains the callbacks that Windows uses to understand the virtual graphics adapter and attached monitors.

### `DxgkDdiAddDevice`
*   **Signature:** `NTSTATUS DxgkDdiAddDevice(IN_CONST_PDEVICE_OBJECT PhysicalDeviceObject, OUT_PPVOID MiniportDeviceContext)`
*   **Role:** Triggered when the OS detects the virtual graphics adapter.
*   **Logic:**
    1.  Allocate a custom `CAPDRV_DEVICE_CONTEXT` structure.
    2.  Save the `PhysicalDeviceObject` (required later for VMBus allocation).
    3.  Return the context pointer to `dxgkrnl`.

### `DxgkDdiStartDevice`
*   **Signature:** `NTSTATUS DxgkDdiStartDevice(IN_CONST_PVOID MiniportDeviceContext, IN_PDXGK_START_INFO DxgkStartInfo, IN_PDXGKRNL_INTERFACE DxgkInterface, OUT_PULONG NumberOfVideoPresentSources, OUT_PULONG NumberOfChildren)`
*   **Role:** Initializes the adapter, registers the virtual monitor, and starts the VMBus.
*   **Logic:**
    1.  Save the `DxgkInterface` table to access `DxgkCb*` kernel callbacks.
    2.  Set `NumberOfVideoPresentSources = 1` and `NumberOfChildren = 1` (representing our single virtual clone target).
    3.  **Critical:** Call `VmbServerInitialize` (from `vmbus_server.c`) to allocate and enable the VMBus Server Channel.

### `DxgkDdiQueryChildRelations`
*   **Role:** Informs the OS about the monitor attached to the adapter.
*   **Logic:** Populate `ChildRelations[0]` with `TypeVideoOutput` and set the Hot Plug Detect (HPD) awareness flag to indicate the virtual monitor is permanently connected.

### `DxgkDdiQueryDeviceDescriptor`
*   **Role:** Provides the EDID (Extended Display Identification Data) to the OS.
*   **Logic:** Copy a hardcoded, 128-byte EDID array into `DeviceDescriptor->DescriptorBuffer`. *Strategic Note: This EDID must report support for high resolutions (1080p, 1440p, 4K) to ensure the OS "Clones" the physical display at native resolution without downscaling.*

---

## 3. `wddm_miniport.c` & `gpu_shared_mem.c` - Zero-Copy GPU Allocation

This is the core of the Zero-Copy architecture.

### `DxgkDdiCreateAllocation`
*   **Signature:** `NTSTATUS DxgkDdiCreateAllocation(IN_CONST_HANDLE hAdapter, INOUT_PDXGKARG_CREATEALLOCATION pCreateAllocation)`
*   **Role:** Allocates physical memory for the display surface.
*   **Logic:**
    1.  For the primary display allocation, request VidMm to make the buffer cross-partition visible.
    2.  Set `Flags.GpuVisible = 1` and `Flags.SharedResource = 1`.
    3.  Set `Alignment = PAGE_SIZE` (4KB alignment is mandatory for Hyper-V mapping).

### `CapDrvExportAllocationToHandle` (Custom Method in `gpu_shared_mem.c`)
*   **Signature:** `NTSTATUS CapDrvExportAllocationToHandle(IN_CONST_HANDLE hAdapter, IN_CONST_PVOID pAllocation, OUT PHANDLE pNtHandle)`
*   **Role:** Converts a WDDM allocation pointer into a globally shareable NT Handle.
*   **Logic:**
    1.  Call `pDxgkInterface->DxgkCbGetStandardAllocationDriverData` to get metadata.
    2.  Initialize `OBJECT_ATTRIBUTES` with `OBJ_KERNEL_HANDLE`.
    3.  Call `ZwCreateSharedHandle(pNtHandle, GENERIC_ALL, &objAttr, pAllocation)`.
    4.  The resulting 64-bit `*pNtHandle` is what we transport to WSL2.

---

## 4. `vmbus_server.c` - The Hyper-V Bridge

Uses the Kernel Mode Client Library (KMCL) to bypass the network stack and send the NT Handle securely to the WSL2 Kernel.

### `VmbServerInitialize` (Custom Method)
*   **Signature:** `NTSTATUS VmbServerInitialize(PDEVICE_OBJECT PhysicalDeviceObject)`
*   **Role:** Creates the VMBus channel endpoint for WSL2.
*   **Logic:**
    1.  Call `VmbChannelAllocate(PhysicalDeviceObject, TRUE, &g_VmbChannel)` (TRUE = Server).
    2.  Call `VmbServerChannelInitSetVmbusHandle(g_VmbChannel, GUID_AIXPM_DISPLAY_BRIDGE)`. A unique 128-bit GUID must be defined; the WSL2 `wslbridge` module will probe for this exact GUID.
    3.  Set `EvtChannelOpened` state callbacks.
    4.  Call `VmbChannelEnable(g_VmbChannel)` to broadcast the Hyper-V "Offer".

### `VmbServerSendPayload` (Custom Method)
*   **Signature:** `NTSTATUS VmbServerSendPayload(HANDLE hNtHandle, UINT64 FenceValue)`
*   **Role:** Pushes the 64-bit NT Handle and current sync Fence into the VMBus ring buffer.
*   **Logic:**
    1.  Construct a payload struct containing the Handle and Fence.
    2.  Call `VmbChannelSendSynchronousRequest` to write into the ring buffer, triggering an interrupt in the Linux guest.

---

## 5. Synchronization (The "Burger" Flip)

If WSL2 reads the VRAM while the Windows Host is in the middle of copying the "Clone" pixels, the AI will process a torn image.

### Fence Signaling
*   **Logic:** 
    1.  When the OS submits a Present/BitBlt command to update the screen, the hardware performs the copy.
    2.  Upon completion, the driver generates a Fence ID.
    3.  Call `pDxgkInterface->DxgkCbSignalSynchronizationObject(...)` with the new Fence Value.
    4.  Transmit this `FenceValue` alongside the NT Handle via VMBus so the Linux `dxgkrnl` knows exactly which hardware fence to wait for before unblocking the Vision AI runtime inference loop.