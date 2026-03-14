# Component A: capdrv (Host WDDM / IDD Driver) Modified Implementation Plan

## Overview
Develop a Windows Display Driver Model (WDDM) Indirect Display Driver (IDD) to create a virtual monitor, clone the physical display buffer to virtual monitor GPUY VRAM buffer, and export the VRAM allocation to WSL2 via Hyper-V VMBus.

## Steps
1. **Virtual Monitor Setup:** Use the Indirect Display Driver Class eXtension (IddCx) to initialize a virtual adapter and register an EDID matching the primary physical display's capabilities including all resolutions. Create virtual monitor matching physical monitor current configuration. Listen for configuration changes and adjust vitual monitor accordingly.
2. **Shared GPU Allocation:** In the driver's allocation logic (e.g., `DxgkDdiCreateAllocation`), create a `GpuVisible` and `SharedResource` buffer (`D3D11_RESOURCE_MISC_SHARED_NTHANDLE`).
3. **OS-Level Multimonitor Topolocy Cloning:** After virtual monitor is configured set the Windows Display topology to "Clone", duplicating the physical screen into the IDD's swap chain losated in GPU VRAM.
4. **VRAM Export:** Use `ZwCreateSharedHandle` to generate an NT Handle for the shared GPU VRAM allocation.
5. **VMBus Server:** Implement a VMBus Server Channel (using `Vmbkmcl.sys`) to "offer" a synthetic device channel to the WSL2 guest.
6. **Handle Transmission:** Send the NT Handle across the VMBus channel to the Linux guest.
7. **Synchronization:** Implement GPU Fence signaling so the Linux guest knows when a full frame has been cloned and is ready for reading.