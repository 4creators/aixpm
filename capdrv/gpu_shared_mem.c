//
// SPDX-License-Identifier: MIT
//
// Copyright © 2026 Jacek Błaszczyński and AIXPM Contributors
//

//******************************************************************************
//
// File Name:
//     gpu_shared_mem.c
//
// Abstract:
//     Implementation of cross-partition GPU Virtual Memory management.
//     Handles the generation of NT Handles from WDDM GPU allocations using 
//     dynamic resolution of undocumented kernel routines.
//
// Environment:
//     Kernel mode only.
//
//******************************************************************************

#include "gpu_shared_mem.h"

// Define the function pointer type for ZwCreateSharedHandle
typedef NTSTATUS (*PZW_CREATE_SHARED_HANDLE)(
    OUT PHANDLE SharedHandle,
    IN ACCESS_MASK DesiredAccess,
    IN POBJECT_ATTRIBUTES ObjectAttributes,
    IN PVOID Object
);

//******************************************************************************
//
// Routine Description:
//     Dynamically resolves and calls ZwCreateSharedHandle.
//
// Arguments:
//     pNtHandle - Output pointer to receive the handle.
//     DesiredAccess - Access mask (e.g., GENERIC_ALL).
//     ObjectAttributes - Object attributes (should specify OBJ_KERNEL_HANDLE).
//     pAllocation - The WDDM standard allocation driver data pointer.
//
// Return Value:
//     NTSTATUS.
//
//******************************************************************************
static NTSTATUS InvokeZwCreateSharedHandle(
    OUT PHANDLE pNtHandle,
    IN ACCESS_MASK DesiredAccess,
    IN POBJECT_ATTRIBUTES ObjectAttributes,
    IN PVOID pAllocation
)
{
    UNICODE_STRING routineName;
    PZW_CREATE_SHARED_HANDLE pZwCreateSharedHandle = NULL;

    RtlInitUnicodeString(&routineName, L"ZwCreateSharedHandle");

    // Retrieve the address of the undocumented routine from ntoskrnl
    pZwCreateSharedHandle = (PZW_CREATE_SHARED_HANDLE)MmGetSystemRoutineAddress(&routineName);

    if (pZwCreateSharedHandle == NULL) {
        KdPrint(("capdrv: Failed to resolve ZwCreateSharedHandle\n"));
        return STATUS_NOT_FOUND;
    }

    return pZwCreateSharedHandle(pNtHandle, DesiredAccess, ObjectAttributes, pAllocation);
}

//******************************************************************************
//
// Routine Description:
//     Converts a WDDM allocation pointer into a globally shareable NT Handle.
//     This handle is what we will transport over VMBus to WSL2.
//
// Arguments:
//     DeviceContext - Our adapter context.
//     pAllocation - The allocation pointer created in DxgkDdiCreateAllocation.
//     pNtHandle - Output pointer to receive the 64-bit NT Handle.
//
// Return Value:
//     NTSTATUS.
//
//******************************************************************************
NTSTATUS CapDrvExportAllocationToHandle(
    IN_CONST_PCAPDRV_DEVICE_CONTEXT DeviceContext,
    IN_CONST_PVOID pAllocation,
    OUT PHANDLE pNtHandle
)
{
    NTSTATUS status;
    DXGKARG_GETSTANDARDALLOCATIONDRIVERDATA getStandardData = {0};
    OBJECT_ATTRIBUTES objAttr;

    KdPrint(("capdrv: CapDrvExportAllocationToHandle\n"));

    if (!DeviceContext || !pAllocation || !pNtHandle) {
        return STATUS_INVALID_PARAMETER;
    }

    *pNtHandle = NULL;

    // 1. Get the standard driver data for this allocation
    getStandardData.hAllocation = pAllocation;
    
    // Query the DirectX Graphics Kernel for the core allocation metadata.
    // This underlying object is what we actually need to wrap in an NT Handle.
    status = DeviceContext->DxgkInterface.DxgkCbGetStandardAllocationDriverData(
        DeviceContext->DxgkInterface.DeviceHandle, 
        &getStandardData
    );

    if (!NT_SUCCESS(status)) {
        KdPrint(("capdrv: DxgkCbGetStandardAllocationDriverData failed: 0x%X\n", status));
        return status;
    }

    // 2. Initialize Object Attributes for a Kernel Handle
    // OBJ_KERNEL_HANDLE ensures the handle is created in the system process context
    // and cannot be manipulated by unprivileged user-mode processes.
    InitializeObjectAttributes(&objAttr, NULL, OBJ_KERNEL_HANDLE, NULL, NULL);

    // 3. Create the NT Handle for the shared VRAM allocation
    // We dynamically invoke ZwCreateSharedHandle to grant GENERIC_ALL access
    // to the underlying WDDM allocation object.
    status = InvokeZwCreateSharedHandle(
        pNtHandle, 
        GENERIC_ALL, 
        &objAttr, 
        getStandardData.pAllocationPrivateDriverData // The pointer to wrap
    );

    if (NT_SUCCESS(status)) {
        KdPrint(("capdrv: Successfully created Shared NT Handle: %p\n", *pNtHandle));
    } else {
        KdPrint(("capdrv: ZwCreateSharedHandle execution failed: 0x%X\n", status));
    }

    return status;
}
