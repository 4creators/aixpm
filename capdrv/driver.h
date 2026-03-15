//
// SPDX-License-Identifier: MIT
//
// Copyright © 2026 Jacek Błaszczyński and AIXPM Contributors
//

//******************************************************************************
//
// File Name:
//     driver.h
//
// Abstract:
//     This file contains the core definitions and forward declarations for the
//     capdrv Windows Display Driver Model (WDDM) Kernel-Mode Display Only Driver.
//     It uses a pure WDM/WDDM architecture.
//     
//     capdrv acts as a virtual graphics adapter. It creates a virtual monitor 
//     that the Windows OS can "Clone" the physical display to. It is responsible 
//     for allocating GPU-visible memory (VRAM) that can be shared across 
//     partition boundaries (via Hyper-V) to a WSL2 Linux guest.
//
// Environment:
//     Kernel mode only.
//
//******************************************************************************

#ifndef CAPDRV_DRIVER_H
#define CAPDRV_DRIVER_H

#pragma once

#include <ntddk.h>
#include <dispmprt.h>

//******************************************************************************
// Driver Entry Points
//******************************************************************************

//******************************************************************************
// Routine Description:
//     This is the main entry point for the WDDM driver. It initializes the 
//     DRIVER_INITIALIZATION_DATA structure with pointers to our DxgkDdi* 
//     callbacks and registers the driver with the DirectX Graphics Kernel.
//
// Arguments:
//     DriverObject - Pointer to the driver object created by the I/O manager.
//     RegistryPath - Pointer to the driver's registry path.
//
// Return Value:
//     NTSTATUS indicating success or failure of the dxgkrnl registration.
//******************************************************************************
DRIVER_INITIALIZE DriverEntry;

//******************************************************************************
// Routine Description:
//     Called by the OS when the driver is being unloaded. Responsible for 
//     cleaning up global resources and unregistering from dxgkrnl.
//
// Arguments:
//     None.
//
// Return Value:
//     None.
//******************************************************************************
VOID DxgkDdiUnload(VOID);

//******************************************************************************
// WDDM Miniport Callbacks (Implemented in wddm_miniport.c)
//******************************************************************************

//******************************************************************************
// Routine Description:
//     Called when the OS detects our virtual graphics adapter. We allocate 
//     our device context here.
//
// Arguments:
//     PhysicalDeviceObject - The physical device object for this adapter instance.
//     MiniportDeviceContext - Output pointer to our allocated context structure.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiAddDevice(
    IN_CONST_PDEVICE_OBJECT PhysicalDeviceObject,
    OUT_PPVOID MiniportDeviceContext
);

//******************************************************************************
// Routine Description:
//     Initializes the adapter, registers the virtual monitor, and starts 
//     the VMBus server channel.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     DxgkStartInfo - Information about the start request.
//     DxgkInterface - Table of callbacks into the DirectX kernel (dxgkrnl).
//     NumberOfVideoPresentSources - Output: number of display sources.
//     NumberOfChildren - Output: number of child devices/monitors.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiStartDevice(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_PDXGK_START_INFO DxgkStartInfo,
    IN_PDXGKRNL_INTERFACE DxgkInterface,
    OUT_PULONG NumberOfVideoPresentSources,
    OUT_PULONG NumberOfChildren
);

//******************************************************************************
// Routine Description:
//     Stops the device and cleans up resources allocated in StartDevice.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiStopDevice(
    IN_CONST_PVOID MiniportDeviceContext
);

//******************************************************************************
// Routine Description:
//     Called when the device is being removed. Frees the device context.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiRemoveDevice(
    IN_CONST_PVOID MiniportDeviceContext
);

//******************************************************************************
// Routine Description:
//     Dispatches legacy I/O control requests (rarely used in modern WDDM, 
//     but required to be implemented).
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     VidPnSourceId - Source ID for the request.
//     VideoRequestPacket - The request packet.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiDispatchIoRequest(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_ULONG VidPnSourceId,
    IN_PVIDEO_REQUEST_PACKET VideoRequestPacket
);

//******************************************************************************
// Routine Description:
//     Handles power state transitions for the virtual adapter.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     HardwareUid - ID of the hardware component.
//     DevicePowerState - The requested power state.
//     ActionType - The power action.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiSetPowerState(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_ULONG HardwareUid,
    IN_DEVICE_POWER_STATE DevicePowerState,
    IN_POWER_ACTION ActionType
);

//******************************************************************************
// Routine Description:
//     Informs the OS about the children (monitors) attached to the adapter.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     ChildRelations - Array of child descriptors to fill.
//     ChildRelationsSize - Size of the array in bytes.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiQueryChildRelations(
    IN_CONST_PVOID MiniportDeviceContext,
    INOUT_PDXGK_CHILD_DESCRIPTOR ChildRelations,
    IN_ULONG ChildRelationsSize
);

//******************************************************************************
// Routine Description:
//     Queries the hot-plug status of a child device (always connected for us).
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     ChildStatus - Structure to fill with the status.
//     NonDestructiveOnly - If true, do not perform destructive checks.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiQueryChildStatus(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_PDXGK_CHILD_STATUS ChildStatus,
    IN_BOOLEAN NonDestructiveOnly
);

//******************************************************************************
// Routine Description:
//     Provides the EDID (Extended Display Identification Data) to the OS, 
//     defining the resolutions our virtual monitor supports.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     ChildUid - ID of the child.
//     DeviceDescriptor - Structure to fill with the EDID.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiQueryDeviceDescriptor(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_ULONG ChildUid,
    INOUT_PDXGK_DEVICE_DESCRIPTOR DeviceDescriptor
);

//******************************************************************************
// Routine Description:
//     Provides general capabilities and information about our virtual adapter.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     pQueryAdapterInfo - Structure indicating what info is requested and where to store it.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiQueryAdapterInfo(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_CONST_PDXGKARG_QUERYADAPTERINFO pQueryAdapterInfo
);

//******************************************************************************
// Routine Description:
//     The core Zero-Copy allocation routine. Called to allocate VRAM. We must 
//     flag the allocation as GpuVisible and SharedResource here.
//
// Arguments:
//     hAdapter - Handle to the adapter.
//     pCreateAllocation - Details of the requested allocation.
//
// Return Value:
//     NTSTATUS.
//******************************************************************************
NTSTATUS DxgkDdiCreateAllocation(
    IN_CONST_HANDLE hAdapter,
    INOUT_PDXGKARG_CREATEALLOCATION pCreateAllocation
);

#endif // CAPDRV_DRIVER_H
