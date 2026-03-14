# Component A: capdrv (Screen Capture KMDF Driver) Implementation Plan

## Overview
Develop a Kernel-Mode Driver Framework (KMDF) driver to hook the DirectX 9 kernel-mode stack for low-latency frame capture.

## Steps
1. **Create Template Driver Project:** User will use VS2022 and WDK to create standard KMDF driver project
2. **Driver Skeleton:** Implement `DriverEntry`, `EvtDeviceAdd`, and basic I/O control (IOCTL) handling.
3. **Kernel Hooking Research:** Analyze symbols of PDB files for this drivers provided by user. Identify several most interesting symbols to hook. After user acceptance based on debugger dissamlay of code design hooking techniques. Identify the exact offsets or symbols for `DxgkPresent` in `dxgkrnl.sys` or `win32kbase.sys`.
4. **Memory Management:** Implement a Shared Memory mechanism (e.g., `MmAllocatePagesForMdl`) for user-mode access to frame data.
5. **Frame Extraction:** Implement the logic to intercept frame presentation and copy the Region of Interest (ROI) to the shared buffer.
6. **Testing & Signing:** Test in a Virtual Machine with "Test Mode" enabled. Use a signing service or a vulnerable driver for production-like testing.
