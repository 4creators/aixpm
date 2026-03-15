//
// SPDX-License-Identifier: MIT
//
// Copyright © 2026 Jacek Błaszczyński and AIXPM Contributors
//

//******************************************************************************
//
// File Name:
//     vmbus_server.c
//
// Abstract:
//     This file implements the Hyper-V VMBus server logic for the capdrv driver.
//     It uses the Kernel Mode Client Library (KMCL) to offer a synthetic device 
//     channel to the WSL2 guest and transports the shared VRAM NT Handles.
//
// Environment:
//     Kernel mode only.
//
//******************************************************************************

#include <initguid.h>
#include "wddm_miniport.h"
#include "vmbus_server.h"

//******************************************************************************
// VMBus Callback Prototypes
//******************************************************************************

EVT_VMB_CHANNEL_OPENED EvtChannelOpened;
EVT_VMB_CHANNEL_CLOSED EvtChannelClosed;

//******************************************************************************
//
// Routine Description:
//     Called when the WSL2 guest successfully connects to our VMBus offer.
//
// Arguments:
//     Channel - The VMBus channel that was opened.
//
// Return Value:
//     NTSTATUS.
//
//******************************************************************************
_Use_decl_annotations_
NTSTATUS
EvtChannelOpened(
    VMBCHANNEL Channel
)
{
    KdPrint(("capdrv: VMBus Channel Opened by Guest!\n"));
    UNREFERENCED_PARAMETER(Channel);
    return STATUS_SUCCESS;
}

//******************************************************************************
//
// Routine Description:
//     Called when the WSL2 guest disconnects from our VMBus offer.
//
// Arguments:
//     Channel - The VMBus channel that was closed.
//
// Return Value:
//     None.
//
//******************************************************************************
_Use_decl_annotations_
VOID
EvtChannelClosed(
    VMBCHANNEL Channel
)
{
    KdPrint(("capdrv: VMBus Channel Closed by Guest.\n"));
    UNREFERENCED_PARAMETER(Channel);
}

//******************************************************************************
//
// Routine Description:
//     Queries the VMBus Kernel Mode Client Library (KMCL) interface.
//
// Arguments:
//     DeviceObject - The PDO to send the query to.
//     KmclInterface - Pointer to the structure to receive the interface.
//
// Return Value:
//     NTSTATUS.
//
//******************************************************************************
NTSTATUS CapDrvQueryKmclInterface(
    IN PDEVICE_OBJECT DeviceObject,
    OUT PKMCL_SERVER_INTERFACE_V1 KmclInterface
)
{
    KEVENT event;
    PIRP irp;
    IO_STATUS_BLOCK ioStatusBlock;
    PIO_STACK_LOCATION irpStack;
    NTSTATUS status;

    KeInitializeEvent(&event, NotificationEvent, FALSE);

    irp = IoBuildSynchronousFsdRequest(
        IRP_MJ_PNP,
        DeviceObject,
        NULL,
        0,
        NULL,
        &event,
        &ioStatusBlock
    );

    if (!irp) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    irpStack = IoGetNextIrpStackLocation(irp);
    irpStack->MinorFunction = IRP_MN_QUERY_INTERFACE;
    irpStack->Parameters.QueryInterface.InterfaceType = (LPGUID)&KMCL_SERVER_INTERFACE_TYPE;
    irpStack->Parameters.QueryInterface.Size = sizeof(KMCL_SERVER_INTERFACE_V1);
    irpStack->Parameters.QueryInterface.Version = KMCL_SERVER_INTERFACE_VERSION_V1;
    irpStack->Parameters.QueryInterface.Interface = (PINTERFACE)KmclInterface;
    irpStack->Parameters.QueryInterface.InterfaceSpecificData = NULL;

    irp->IoStatus.Status = STATUS_NOT_SUPPORTED;

    status = IoCallDriver(DeviceObject, irp);

    if (status == STATUS_PENDING) {
        KeWaitForSingleObject(&event, Executive, KernelMode, FALSE, NULL);
        status = ioStatusBlock.Status;
    }

    return status;
}

//******************************************************************************
//
// Routine Description:
//     Initializes the VMBus Server Channel, registering it with the Hyper-V 
//     VMBus framework to "offer" a connection to the WSL2 guest.
//
// Arguments:
//     DeviceContext - Pointer to our driver's device context.
//
// Return Value:
//     NTSTATUS indicating success or failure.
//
//******************************************************************************
NTSTATUS VmbServerInitialize(
    IN PCAPDRV_DEVICE_CONTEXT DeviceContext
)
{
    NTSTATUS status;

    KdPrint(("capdrv: VmbServerInitialize\n"));

    if (!DeviceContext || !DeviceContext->PhysicalDeviceObject) {
        return STATUS_INVALID_PARAMETER;
    }

    // Query the KMCL Interface
    status = CapDrvQueryKmclInterface(DeviceContext->PhysicalDeviceObject, &DeviceContext->KmclInterface);
    if (!NT_SUCCESS(status)) {
        KdPrint(("capdrv: Failed to query KMCL Server Interface with status 0x%X\n", status));
        return status;
    }
    DeviceContext->KmclInitialized = TRUE;

    //
    // Allocate a VMBus Channel as a server (IsServer = TRUE)
    //
    status = DeviceContext->KmclInterface.VmbChannelAllocate(
        DeviceContext->PhysicalDeviceObject,
        TRUE, // IsServer
        &DeviceContext->VmbChannel
    );

    if (!NT_SUCCESS(status)) {
        KdPrint(("capdrv: VmbChannelAllocate failed with status 0x%X\n", status));
        return status;
    }

    //
    // Set the specific GUID that identifies our bridge to the WSL2 guest
    //
    status = DeviceContext->KmclInterface.VmbServerChannelInitSetTargetInterfaceId(
        DeviceContext->VmbChannel,
        GUID_AIXPM_DISPLAY_BRIDGE,
        GUID_AIXPM_DISPLAY_BRIDGE
    );

    if (!NT_SUCCESS(status)) {
        KdPrint(("capdrv: VmbServerChannelInitSetTargetInterfaceId failed with status 0x%X\n", status));
        DeviceContext->KmclInterface.VmbChannelCleanup(DeviceContext->VmbChannel);
        DeviceContext->VmbChannel = NULL;
        return status;
    }

    //
    // Register the state callbacks (Opened/Closed)
    //
    VMB_CHANNEL_STATE_CHANGE_CALLBACKS stateCallbacks;
    VMB_CHANNEL_STATE_CHANGE_CALLBACKS_INIT(&stateCallbacks);
    stateCallbacks.EvtChannelOpened = EvtChannelOpened;
    stateCallbacks.EvtChannelClosed = EvtChannelClosed;

    status = DeviceContext->KmclInterface.VmbChannelInitSetStateChangeCallbacks(
        DeviceContext->VmbChannel,
        &stateCallbacks
    );

    if (!NT_SUCCESS(status)) {
        KdPrint(("capdrv: VmbChannelInitSetStateChangeCallbacks failed with status 0x%X\n", status));
        DeviceContext->KmclInterface.VmbChannelCleanup(DeviceContext->VmbChannel);
        DeviceContext->VmbChannel = NULL;
        return status;
    }

    //
    // Enable the channel. This causes Hyper-V to offer the channel to the guest.
    //
    status = DeviceContext->KmclInterface.VmbChannelEnable(DeviceContext->VmbChannel);

    if (!NT_SUCCESS(status)) {
        KdPrint(("capdrv: VmbChannelEnable failed with status 0x%X\n", status));
        DeviceContext->KmclInterface.VmbChannelCleanup(DeviceContext->VmbChannel);
        DeviceContext->VmbChannel = NULL;
        return status;
    }

    KdPrint(("capdrv: VMBus Channel successfully initialized and offered.\n"));

    return STATUS_SUCCESS;
}

//******************************************************************************
//
// Routine Description:
//     Cleans up and closes the VMBus Server Channel, unregistering it from 
//     the Hyper-V framework.
//
// Arguments:
//     DeviceContext - Pointer to our driver's device context.
//
// Return Value:
//     None.
//
//******************************************************************************
VOID VmbServerCleanup(
    IN PCAPDRV_DEVICE_CONTEXT DeviceContext
)
{
    KdPrint(("capdrv: VmbServerCleanup\n"));

    if (DeviceContext && DeviceContext->VmbChannel && DeviceContext->KmclInitialized) {
        // Disable the channel to stop accepting new messages
        DeviceContext->KmclInterface.VmbChannelDisable(DeviceContext->VmbChannel);
        
        // Cleanup and free resources associated with the channel
        DeviceContext->KmclInterface.VmbChannelCleanup(DeviceContext->VmbChannel);
        
        DeviceContext->VmbChannel = NULL;
    }
}

//******************************************************************************
//
// Routine Description:
//     Transmits the NT Handle and Fence Value payload over the established 
//     VMBus channel to the connected WSL2 guest.
//
// Arguments:
//     DeviceContext - Pointer to our driver's device context.
//     hNtHandle - The NT Handle to share.
//     FenceValue - The synchronization fence value.
//
// Return Value:
//     NTSTATUS indicating success or failure of the transmission.
//
//******************************************************************************
NTSTATUS VmbServerSendPayload(
    IN PCAPDRV_DEVICE_CONTEXT DeviceContext, 
    IN HANDLE hNtHandle, 
    IN UINT64 FenceValue
)
{
    NTSTATUS status;
    CAPDRV_VMBUS_PAYLOAD payload;

    if (!DeviceContext || !DeviceContext->VmbChannel || !DeviceContext->KmclInitialized) {
        return STATUS_INVALID_PARAMETER;
    }

    // Prepare the payload
    payload.NtHandle = (UINT64)hNtHandle;
    payload.FenceValue = FenceValue;

    // Send the data synchronously over the channel ring buffer
    status = DeviceContext->KmclInterface.VmbChannelSendSynchronousRequest(
        DeviceContext->VmbChannel,
        &payload,
        sizeof(payload),
        NULL, // ExternalDataMdl
        0,    // Flags
        NULL, // CompletionBuffer
        NULL, // CompletionBufferSize
        NULL  // Timeout
    );

    if (!NT_SUCCESS(status)) {
        KdPrint(("capdrv: VmbChannelSendSynchronousRequest failed with status 0x%X\n", status));
        return status;
    }

    KdPrint(("capdrv: Successfully sent NT Handle 0x%llX and Fence Value %llu via VMBus.\n", payload.NtHandle, payload.FenceValue));

    return STATUS_SUCCESS;
}
