# Component B: wslbridge (Linux Kernel Module / C++ Bridge) Modified Implementation Plan

## Overview
Develop a Linux Kernel Module (LKM) as a kernel-mode bridge from Windows into WSL2. The LKM acts as a VMBus Consumer to receive the NT Handle from the Windows Host. The bridge then uses `dxgkrnl` to map that handle into the WSL2 GPU Virtual Address (GPUVA) space, exposing the shared VRAM and sync signals to the AI engine. Remeber that using this LKM driver would require rebuilding WSL Linux kernel to create new WSL system distro used by project.

## Steps
1. **VMBus Consumer Driver (LKM):** Write a Linux Kernel Module that registers with the Hyper-V bus (`hv_vmbus`). It must listen for the specific synthetic device GUID offered by the Windows `capdrv` driver. Plan how to include it rebuild WSL Linux kernel system distro.
2. **Handle Reception:** Implement the ring buffer callback to extract the NT Handle (and any Fence IDs) from the VMBus messages sent by the Host.
3. **dxgkrnl Interop:** Extend the LKM to use IOCTLs (`D3DKMT_OPENOBJECTFROMNTHANDLE` and `D3DKMT_MAPCONTEXTALLOCATION`) to import the Windows NT Handle.
4. **GPU Virtual Address (GPUVA) Mapping:** Map the imported Windows GPU VRAM allocation directly into the Linux guest's GPU VRAM address space, ensuring zero-copy access.
5. **Fence Synchronization:** Implement a waiting mechanism using `D3DKMT_WAITFORSYNCHRONIZATIONOBJECTFROMGPU` to block execution until the Host signals that the cloned frame has finished rendering into the VRAM.
6. **User-Space Export:** Expose the resulting `GpuVirtualAddress` and the synchronization trigger to the user-space Python/PyTorch AI applications so they can ingest the VRAM buffer directly.
7. **Native AI Runtime Integration:** Implement an interface (e.g., C++ shared library or Python bindings) to pass the `GpuVirtualAddress` directly to a high-performance native AI runtime like NVIDIA TensorRT or ONNX Runtime (with CUDA Execution Provider). This bypasses PyTorch overhead and maximizes inference speed on the zero-copy VRAM buffer.