//
// SPDX-License-Identifier: MIT
//
// Copyright © 2026 Jacek Błaszczyński and AIXPM Contributors
//

//******************************************************************************
//
// File Name:
//     driver.c
//
// Abstract:
//     This file contains the WDM driver entry and unload routines for 
//     the capdrv WDDM Kernel-Mode Display Only Driver (KMDOD). 
//     
//     It initializes the DirectX Graphics Kernel (dxgkrnl) interface. 
//     This driver operates as a pure WDDM/WDM component.
//
// Environment:
//     Kernel mode only.
//
//******************************************************************************

#include "driver.h"

#pragma alloc_text(INIT, DriverEntry)
#pragma alloc_text(PAGE, DxgkDdiUnload)

//******************************************************************************
//
// Routine Description:
//     This is the main entry point for the WDDM driver. It initializes the 
//     DRIVER_INITIALIZATION_DATA structure with pointers to our DxgkDdi* 
//     callbacks and registers the driver with the DirectX Graphics Kernel (dxgkrnl).
//
// Arguments:
//     DriverObject - Pointer to the driver object created by the I/O manager.
//     RegistryPath - Pointer to the driver's registry path.
//
// Return Value:
//     NTSTATUS indicating success or failure of the dxgkrnl registration.
//
//******************************************************************************
NTSTATUS
DriverEntry(
    _In_ PDRIVER_OBJECT  DriverObject,
    _In_ PUNICODE_STRING RegistryPath
)
{
    NTSTATUS status;
    DRIVER_INITIALIZATION_DATA DriverInitData = {0};

    KdPrint(("capdrv: DriverEntry - Initializing WDDM Miniport (Pure WDM)\n"));

    // Ensure the structure is zeroed out before use
    RtlZeroMemory(&DriverInitData, sizeof(DriverInitData));

    // We target WDDM 2.0+ to support modern GPU-PV features
    DriverInitData.Version = DXGKDDI_INTERFACE_VERSION_WDDM2_0;

    // Set up the required DxgkDdi* callbacks
    // These functions will be implemented in wddm_miniport.c
    DriverInitData.DxgkDdiAddDevice               = DxgkDdiAddDevice;
    DriverInitData.DxgkDdiStartDevice             = DxgkDdiStartDevice;
    DriverInitData.DxgkDdiStopDevice              = DxgkDdiStopDevice;
    DriverInitData.DxgkDdiRemoveDevice            = DxgkDdiRemoveDevice;
    DriverInitData.DxgkDdiDispatchIoRequest       = DxgkDdiDispatchIoRequest;
    DriverInitData.DxgkDdiSetPowerState           = DxgkDdiSetPowerState;
    DriverInitData.DxgkDdiQueryChildRelations     = DxgkDdiQueryChildRelations;
    DriverInitData.DxgkDdiQueryChildStatus        = DxgkDdiQueryChildStatus;
    DriverInitData.DxgkDdiQueryDeviceDescriptor   = DxgkDdiQueryDeviceDescriptor;
    DriverInitData.DxgkDdiQueryAdapterInfo        = DxgkDdiQueryAdapterInfo;
    DriverInitData.DxgkDdiCreateAllocation        = DxgkDdiCreateAllocation;
    DriverInitData.DxgkDdiUnload                  = DxgkDdiUnload;
    
    // Register our driver with the DirectX Graphics Kernel
    status = DxgkInitialize(DriverObject, RegistryPath, &DriverInitData);

    if (!NT_SUCCESS(status)) {
        KdPrint(("capdrv: DxgkInitialize failed with status 0x%X\n", status));
        return status;
    }

    KdPrint(("capdrv: DriverEntry - Initialization successful\n"));

    return STATUS_SUCCESS;
}

//******************************************************************************
//
// Routine Description:
//     Called by the OS when the driver is being unloaded. Responsible for 
//     cleaning up global resources and unregistering from dxgkrnl.
//
// Arguments:
//     None.
//
// Return Value:
//     None.
//
//******************************************************************************
VOID
DxgkDdiUnload(
    VOID
)
{
    PAGED_CODE();
    
    KdPrint(("capdrv: DxgkDdiUnload\n"));

    // Nothing to do here for now. dxgkrnl handles unregistration.
}
