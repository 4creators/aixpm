# Component C: infeng (Vision & Inference Engine - WSL2) Modified Implementation Plan

## Overview
A high-performance C++ or other native AI inference engine running in WSL2. It leverages the CUDA External Memory API to perform zero-copy object detection directly on the GPU Virtual Address (GPUVA) VRAM buffer exported by `wslbridge`. To maximize speed and bypass framework overhead, it uses a native AI runtime like NVIDIA TensorRT or ONNX Runtime (with CUDA Execution Provider).

## Steps
0. **Native Runtime Availability Analysis** Analyze available fast native runtimes available for implementation. Check benchmarks, stability, availability of source code which can be used with AI Vision models. Analyze available AI Vision models and propose which one to choose based on objective data.
1. **Environment Setup:** Configure the WSL2 environment with prerequisites required for selected runtime. Prepare a C++ project or a Python environment with necessary bindings.
2. **Model Preparation:** Export the trained AI Vision model to required format and compile it into an optimized native engine.
3. **Memory Import & Binding:** Receive the 64-bit `GpuVirtualAddress` and sync triggers from the `wslbridge` component. Use the CUDA External Memory API (`cudaExternalMemoryImport`) or equivalent for other platforms to map this address to a native GPU/runtime device pointer. First implement it using CUDA.
4. **Zero-Copy Tensor Integration:** Map the native device pointer directly into the native AI runtime's input tensors. Ensure no data is copied from GPU to CPU memory during this process.
5. **Pre-processing (GPU-Accelerated):** Implement a CUDA kernel or use other hardware-accelerated functions to slice, reformat (e.g., BGRA to BGR/RGB), and normalize the raw VRAM buffer entirely on the GPU before passing it to the inference engine.
6. **Inference Loop:** 
    - Block execution waiting for the `wslbridge` frame-sync signal.
    - Execute the native runtime session directly on the zero-copy GPU memory.
    - Extract image analysis results and confidence scores from the output tensors.
    - Compare with previous resulks to analyze changing data and use prediction heuristics
7. **Output Transmission:** Pass the detected image data to the `ballcalc` component for ballistics calculation.