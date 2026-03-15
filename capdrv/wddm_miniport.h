//
// SPDX-License-Identifier: MIT
//
// Copyright © 2026 Jacek Błaszczyński and AIXPM Contributors
//

//******************************************************************************
//
// File Name:
//     wddm_miniport.h
//
// Abstract:
//     This file contains definitions and internal structures for the WDDM 
//     Kernel-Mode Display Only Driver (KMDOD) implementation of capdrv.
//     It manages the virtual graphics adapter context and declarations for 
//     the core DxgkDdi* callbacks required to simulate a display and 
//     allocate cross-partition VRAM.
//
// Environment:
//     Kernel mode only.
//
//******************************************************************************

#ifndef CAPDRV_WDDM_MINIPORT_H
#define CAPDRV_WDDM_MINIPORT_H

#pragma once

#include <ntddk.h>
#include <dispmprt.h>
#include <vmbuskernelmodeclientlibapi.h>

//******************************************************************************
// Data Structures
//******************************************************************************

//
// Represents the hardware context for a single instance of our virtual adapter.
//
typedef struct _CAPDRV_DEVICE_CONTEXT {
    // The physical device object passed to us by the OS during AddDevice.
    PDEVICE_OBJECT PhysicalDeviceObject;

    // The DirectX Graphics Kernel interface table provided during StartDevice.
    DXGKRNL_INTERFACE DxgkInterface;

    // Add state variables here as needed (e.g., monitor connection status,
    // pointers to global shared memory, fence values, etc.)
    BOOLEAN IsMonitorConnected;
    
    // The KMCL server interface table
    KMCL_SERVER_INTERFACE_V1 KmclInterface;
    BOOLEAN KmclInitialized;

    // The VMBus Channel handle used to communicate with WSL2
    VMBCHANNEL VmbChannel;
    
} CAPDRV_DEVICE_CONTEXT, *PCAPDRV_DEVICE_CONTEXT;

//******************************************************************************
// Function Prototypes (Exported to driver.c)
//******************************************************************************

//******************************************************************************
// Routine Description:
//     Called by the OS when the virtual graphics adapter is detected.
//     Allocates the device context and prepares it for StartDevice.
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
//     Initializes the adapter, registers the virtual monitor child, and 
//     initializes the VMBus server.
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
//     Stops the device.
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
//     Frees the device context allocated in AddDevice.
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
//     Handles legacy video I/O requests. Must be implemented, but usually 
//     returns STATUS_NOT_IMPLEMENTED in modern KMDOD drivers unless 
//     specifically requiring legacy VGA support.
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
//     Handles D-state transitions for the graphics adapter.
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
//     Informs the OS about the nature of our child devices.
//     We declare 1 Video Output (a monitor) that is permanently attached.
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
//     Returns the connection status of the child device.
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
//     Provides the EDID for our virtual monitor so the OS knows what 
//     resolutions to offer (or clone to).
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
//     Provides the OS with info about memory architecture, DMA capabilities, etc.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     pQueryAdapterInfo - Structure indicating what info is requested.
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
//     Handles VRAM memory allocations. This is where we flag the buffer as 
//     GpuVisible and SharedResource for Zero-Copy transfer to WSL2.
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

#endif // CAPDRV_WDDM_MINIPORT_H
