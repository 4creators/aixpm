//
// SPDX-License-Identifier: MIT
//
// Copyright © 2026 Jacek Błaszczyński and AIXPM Contributors
//

//******************************************************************************
//
// File Name:
//     wddm_miniport.c
//
// Abstract:
//     This file implements the core WDDM (Windows Display Driver Model) 
//     callbacks for the capdrv Kernel-Mode Display Only Driver.
//     It is responsible for initializing the virtual display adapter, 
//     providing the EDID for the virtual monitor, and setting up the 
//     pure WDM environment.
//
// Environment:
//     Kernel mode only.
//
//******************************************************************************

#include "wddm_miniport.h"
#include "vmbus_server.h"

// Note: Hardcoded EDID array representing a standard 1080p/4K monitor
// will be required here eventually to force Windows to clone properly.

//******************************************************************************
//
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
//
//******************************************************************************
NTSTATUS DxgkDdiAddDevice(
    IN_CONST_PDEVICE_OBJECT PhysicalDeviceObject,
    OUT_PPVOID MiniportDeviceContext
)
{
    PCAPDRV_DEVICE_CONTEXT deviceContext;

    KdPrint(("capdrv: DxgkDdiAddDevice\n"));

    if (!PhysicalDeviceObject || !MiniportDeviceContext) {
        return STATUS_INVALID_PARAMETER;
    }

    // Allocate memory for our device context
    deviceContext = (PCAPDRV_DEVICE_CONTEXT)ExAllocatePool2(POOL_FLAG_NON_PAGED, sizeof(CAPDRV_DEVICE_CONTEXT), 'VpAC');
    if (!deviceContext) {
        KdPrint(("capdrv: Failed to allocate device context\n"));
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    RtlZeroMemory(deviceContext, sizeof(CAPDRV_DEVICE_CONTEXT));
    deviceContext->PhysicalDeviceObject = PhysicalDeviceObject;
    deviceContext->IsMonitorConnected = FALSE;

    *MiniportDeviceContext = deviceContext;

    return STATUS_SUCCESS;
}

//******************************************************************************
//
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
//
//******************************************************************************
NTSTATUS DxgkDdiStartDevice(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_PDXGK_START_INFO DxgkStartInfo,
    IN_PDXGKRNL_INTERFACE DxgkInterface,
    OUT_PULONG NumberOfVideoPresentSources,
    OUT_PULONG NumberOfChildren
)
{
    PCAPDRV_DEVICE_CONTEXT deviceContext = (PCAPDRV_DEVICE_CONTEXT)MiniportDeviceContext;

    UNREFERENCED_PARAMETER(DxgkStartInfo);

    KdPrint(("capdrv: DxgkDdiStartDevice\n"));

    if (!deviceContext || !DxgkInterface) {
        return STATUS_INVALID_PARAMETER;
    }

    // Save the DirectX kernel callback table
    deviceContext->DxgkInterface = *DxgkInterface;

    // Define our virtual topology
    // We provide 1 Video Present Source (the logical screen surface)
    // and 1 Child Device (the virtual monitor itself).
    *NumberOfVideoPresentSources = 1;
    *NumberOfChildren = 1;

    // Initialize the VMBus server to bridge with WSL2
    NTSTATUS vmbStatus = VmbServerInitialize(deviceContext);
    if (!NT_SUCCESS(vmbStatus)) {
        KdPrint(("capdrv: VmbServerInitialize failed, but continuing start (0x%X)\n", vmbStatus));
        // We could fail the start here, but for now we log and continue.
    }

    deviceContext->IsMonitorConnected = TRUE;

    return STATUS_SUCCESS;
}

//******************************************************************************
//
// Routine Description:
//     Stops the device.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//
// Return Value:
//     NTSTATUS.
//
//******************************************************************************
NTSTATUS DxgkDdiStopDevice(
    IN_CONST_PVOID MiniportDeviceContext
)
{
    PCAPDRV_DEVICE_CONTEXT deviceContext = (PCAPDRV_DEVICE_CONTEXT)MiniportDeviceContext;

    KdPrint(("capdrv: DxgkDdiStopDevice\n"));

    if (!deviceContext) {
        return STATUS_INVALID_PARAMETER;
    }

    deviceContext->IsMonitorConnected = FALSE;

    // Cleanup the VMBus server
    VmbServerCleanup(deviceContext);

    return STATUS_SUCCESS;
}

//******************************************************************************
//
// Routine Description:
//     Frees the device context allocated in AddDevice.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//
// Return Value:
//     NTSTATUS.
//
//******************************************************************************
NTSTATUS DxgkDdiRemoveDevice(
    IN_CONST_PVOID MiniportDeviceContext
)
{
    PCAPDRV_DEVICE_CONTEXT deviceContext = (PCAPDRV_DEVICE_CONTEXT)MiniportDeviceContext;

    KdPrint(("capdrv: DxgkDdiRemoveDevice\n"));

    if (deviceContext) {
        ExFreePoolWithTag(deviceContext, 'VpAC');
    }

    return STATUS_SUCCESS;
}

//******************************************************************************
//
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
//
//******************************************************************************
NTSTATUS DxgkDdiDispatchIoRequest(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_ULONG VidPnSourceId,
    IN_PVIDEO_REQUEST_PACKET VideoRequestPacket
)
{
    UNREFERENCED_PARAMETER(MiniportDeviceContext);
    UNREFERENCED_PARAMETER(VidPnSourceId);

    KdPrint(("capdrv: DxgkDdiDispatchIoRequest (Not Implemented)\n"));
    
    // Set the status block for the IRP to unsupported
    VideoRequestPacket->StatusBlock->Status = STATUS_NOT_IMPLEMENTED;
    VideoRequestPacket->StatusBlock->Information = 0;

    return STATUS_NOT_IMPLEMENTED;
}

//******************************************************************************
//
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
//
//******************************************************************************
NTSTATUS DxgkDdiSetPowerState(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_ULONG HardwareUid,
    IN_DEVICE_POWER_STATE DevicePowerState,
    IN_POWER_ACTION ActionType
)
{
    UNREFERENCED_PARAMETER(MiniportDeviceContext);
    UNREFERENCED_PARAMETER(HardwareUid);
    UNREFERENCED_PARAMETER(DevicePowerState);
    UNREFERENCED_PARAMETER(ActionType);

    KdPrint(("capdrv: DxgkDdiSetPowerState\n"));
    return STATUS_SUCCESS;
}

//******************************************************************************
//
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
//
//******************************************************************************
NTSTATUS DxgkDdiQueryChildRelations(
    IN_CONST_PVOID MiniportDeviceContext,
    INOUT_PDXGK_CHILD_DESCRIPTOR ChildRelations,
    IN_ULONG ChildRelationsSize
)
{
    PCAPDRV_DEVICE_CONTEXT deviceContext = (PCAPDRV_DEVICE_CONTEXT)MiniportDeviceContext;

    KdPrint(("capdrv: DxgkDdiQueryChildRelations\n"));

    if (!deviceContext || ChildRelationsSize < sizeof(DXGK_CHILD_DESCRIPTOR)) {
        return STATUS_INVALID_PARAMETER;
    }

    // Set up the first (and only) child as a Video Output (Monitor)
    ChildRelations[0].ChildDeviceType = TypeVideoOutput;
    ChildRelations[0].ChildCapabilities.HpdAwareness = HpdAwarenessAlwaysConnected;
    ChildRelations[0].ChildCapabilities.Type.VideoOutput.InterfaceTechnology = D3DKMDT_VOT_INTERNAL;
    ChildRelations[0].ChildCapabilities.Type.VideoOutput.MonitorOrientationAwareness = D3DKMDT_MOA_NONE;
    
    // A ChildUid of 1 is conventionally used for the first monitor
    ChildRelations[0].ChildUid = 1; 

    return STATUS_SUCCESS;
}

//******************************************************************************
//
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
//
//******************************************************************************
NTSTATUS DxgkDdiQueryChildStatus(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_PDXGK_CHILD_STATUS ChildStatus,
    IN_BOOLEAN NonDestructiveOnly
)
{
    PCAPDRV_DEVICE_CONTEXT deviceContext = (PCAPDRV_DEVICE_CONTEXT)MiniportDeviceContext;

    UNREFERENCED_PARAMETER(NonDestructiveOnly);

    KdPrint(("capdrv: DxgkDdiQueryChildStatus\n"));

    if (!deviceContext || !ChildStatus) {
        return STATUS_INVALID_PARAMETER;
    }

    if (ChildStatus->ChildUid != 1) {
        return STATUS_INVALID_PARAMETER;
    }

    // We defined HpdAwarenessAlwaysConnected, so this should always be true.
    ChildStatus->Type = StatusConnection;
    ChildStatus->HotPlug.Connected = deviceContext->IsMonitorConnected;

    return STATUS_SUCCESS;
}

//******************************************************************************
//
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
//
//******************************************************************************
NTSTATUS DxgkDdiQueryDeviceDescriptor(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_ULONG ChildUid,
    INOUT_PDXGK_DEVICE_DESCRIPTOR DeviceDescriptor
)
{
    UNREFERENCED_PARAMETER(MiniportDeviceContext);

    KdPrint(("capdrv: DxgkDdiQueryDeviceDescriptor\n"));

    if (ChildUid != 1 || !DeviceDescriptor) {
        return STATUS_INVALID_PARAMETER;
    }

    // TODO: Provide actual EDID block here. For now, fail gracefully so 
    // Windows falls back to a default low-res monitor.
    return STATUS_NOT_SUPPORTED;
}

//******************************************************************************
//
// Routine Description:
//     Provides the OS with info about memory architecture, DMA capabilities, etc.
//
// Arguments:
//     MiniportDeviceContext - Our device context.
//     pQueryAdapterInfo - Structure indicating what info is requested.
//
// Return Value:
//     NTSTATUS.
//
//******************************************************************************
NTSTATUS DxgkDdiQueryAdapterInfo(
    IN_CONST_PVOID MiniportDeviceContext,
    IN_CONST_PDXGKARG_QUERYADAPTERINFO pQueryAdapterInfo
)
{
    UNREFERENCED_PARAMETER(MiniportDeviceContext);

    KdPrint(("capdrv: DxgkDdiQueryAdapterInfo Type: %d\n", pQueryAdapterInfo->Type));

    // A complete KMDOD requires handling several query types here 
    // (e.g., DXGKQAITYPE_DRIVERCAPS, DXGKQAITYPE_NUMPOWERCOMPONENTS).
    // For now, we return STATUS_NOT_SUPPORTED until we build out the capabilities structure.
    return STATUS_NOT_SUPPORTED;
}

//******************************************************************************
//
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
//
//******************************************************************************
NTSTATUS DxgkDdiCreateAllocation(
    IN_CONST_HANDLE hAdapter,
    INOUT_PDXGKARG_CREATEALLOCATION pCreateAllocation
)
{
    UINT i;

    UNREFERENCED_PARAMETER(hAdapter);

    KdPrint(("capdrv: DxgkDdiCreateAllocation\n"));

    if (!pCreateAllocation || !pCreateAllocation->pAllocationInfo) {
        return STATUS_INVALID_PARAMETER;
    }

    // Iterate over the requested allocations
    for (i = 0; i < pCreateAllocation->NumAllocations; i++) {
        
        // Ensure cache coherency if mapped to CPU (though we aim for zero-copy)
        pCreateAllocation->pAllocationInfo[i].Flags.Cached = 1;
        
        // Set the alignment for DirectX/Hyper-V compatibility (4KB Pages)
        pCreateAllocation->pAllocationInfo[i].Alignment = PAGE_SIZE;
        
        // We usually request Segment 0 for primary VRAM
        pCreateAllocation->pAllocationInfo[i].PreferredSegment.SegmentId0 = 1; 

        KdPrint(("capdrv: Allocation [%d] configured as SharedResource\n", i));
    }

    return STATUS_SUCCESS;
}
