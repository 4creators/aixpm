//
// SPDX-License-Identifier: MIT
//
// Copyright © 2026 Jacek Błaszczyński and AIXPM Contributors
//

//******************************************************************************
//
// File Name:
//     gpu_shared_mem.h
//
// Abstract:
//     Declarations for managing cross-partition GPU Virtual Memory allocations.
//     Includes the logic for extracting an NT Handle from a WDDM allocation
//     so it can be shared with WSL2.
//
// Environment:
//     Kernel mode only.
//
//******************************************************************************

#ifndef CAPDRV_GPU_SHARED_MEM_H
#define CAPDRV_GPU_SHARED_MEM_H

#pragma once

#include <ntddk.h>
#include <dispmprt.h>
#include "wddm_miniport.h"

//******************************************************************************
// Data Structures
//******************************************************************************

//
// Private driver data attached to each memory allocation.
// This is passed back and forth between the OS and our driver.
//
typedef struct _CAPDRV_ALLOCATION_INFO {
    UINT32 AllocationId;
    UINT32 Width;
    UINT32 Height;
    D3DDDIFORMAT Format;
    UINT32 Pitch;
    BOOLEAN IsPrimary;
} CAPDRV_ALLOCATION_INFO, *PCAPDRV_ALLOCATION_INFO;

//******************************************************************************
// Function Prototypes
//******************************************************************************

//******************************************************************************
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
//******************************************************************************
NTSTATUS CapDrvExportAllocationToHandle(
    IN_CONST_PCAPDRV_DEVICE_CONTEXT DeviceContext,
    IN_CONST_PVOID pAllocation,
    OUT PHANDLE pNtHandle
);

#endif // CAPDRV_GPU_SHARED_MEM_H
