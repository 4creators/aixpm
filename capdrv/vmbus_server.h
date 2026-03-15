//
// SPDX-License-Identifier: MIT
//
// Copyright © 2026 Jacek Błaszczyński and AIXPM Contributors
//

//******************************************************************************
//
// File Name:
//     vmbus_server.h
//
// Abstract:
//     This file contains definitions and prototypes for the VMBus Server 
//     implementation in the capdrv driver. It provides the mechanism to 
//     transport shared VRAM NT Handles over a Hyper-V VMBus channel to a 
//     WSL2 guest.
//
// Environment:
//     Kernel mode only.
//
//******************************************************************************

#ifndef CAPDRV_VMBUS_SERVER_H
#define CAPDRV_VMBUS_SERVER_H

#pragma once

#include <ntddk.h>
#include <vmbuskernelmodeclientlibapi.h>

//
// Forward declaration of the device context
//
typedef struct _CAPDRV_DEVICE_CONTEXT CAPDRV_DEVICE_CONTEXT, *PCAPDRV_DEVICE_CONTEXT;

//******************************************************************************
// Data Structures and Constants
//******************************************************************************

//
// The unique GUID used to identify our custom VMBus bridge channel to the 
// WSL2 guest (wslbridge LKM).
// {5B5501FB-9B21-4D1E-AE7F-9F79B2EB6E55}
//
DEFINE_GUID(GUID_AIXPM_DISPLAY_BRIDGE, 
0x5b5501fb, 0x9b21, 0x4d1e, 0xae, 0x7f, 0x9f, 0x79, 0xb2, 0xeb, 0x6e, 0x55);

//
// Represents the payload transmitted from the Windows Host to the WSL2 Guest 
// over the VMBus channel.
//
typedef struct _CAPDRV_VMBUS_PAYLOAD {
    // The globally shared NT Handle for the VRAM allocation.
    UINT64 NtHandle;

    // The synchronization fence value indicating when the clone operation is complete.
    UINT64 FenceValue;
} CAPDRV_VMBUS_PAYLOAD, *PCAPDRV_VMBUS_PAYLOAD;

//******************************************************************************
// Function Prototypes
//******************************************************************************

//******************************************************************************
// Routine Description:
//     Initializes the VMBus Server Channel, registering it with the Hyper-V 
//     VMBus framework to "offer" a connection to the WSL2 guest.
//
// Arguments:
//     DeviceContext - Pointer to our driver's device context.
//
// Return Value:
//     NTSTATUS indicating success or failure.
//******************************************************************************
NTSTATUS VmbServerInitialize(
    IN PCAPDRV_DEVICE_CONTEXT DeviceContext
);

//******************************************************************************
// Routine Description:
//     Cleans up and closes the VMBus Server Channel, unregistering it from 
//     the Hyper-V framework.
//
// Arguments:
//     DeviceContext - Pointer to our driver's device context.
//
// Return Value:
//     None.
//******************************************************************************
VOID VmbServerCleanup(
    IN PCAPDRV_DEVICE_CONTEXT DeviceContext
);

//******************************************************************************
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
//******************************************************************************
NTSTATUS VmbServerSendPayload(
    IN PCAPDRV_DEVICE_CONTEXT DeviceContext, 
    IN HANDLE hNtHandle, 
    IN UINT64 FenceValue
);

#endif // CAPDRV_VMBUS_SERVER_H
