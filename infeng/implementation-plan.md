# Component B: infeng (Vision & Inference) Implementation Plan

## Overview
A Python-based inference engine using TensorRT and YOLOv8-Nano to detect targets and crosshairs in real-time.

## Steps
1. **Environment Setup:** Install CUDA, cuDNN, TensorRT, and PyTorch.
2. **Model Training/Fine-Tuning:** Collect and label a dataset of in-game screenshots (targets and crosshairs). Train/Export a YOLOv8-Nano model to ONNX.
3. **TensorRT Conversion:** Convert the ONNX model to an optimized TensorRT engine file (`.engine`) tailored for the target GPU.
4. **Pipeline Implementation:**
    - Read from Shared Memory (provided by `capdrv`).
    - Pre-process: Crop to ROI, normalize, and upload to GPU.
    - Inference: Execute the TensorRT engine.
    - Post-process: Apply Non-Maximum Suppression (NMS) and extract bounding box centers.
5. **Output Queue:** Push results (target/crosshair coordinates) to a shared state for `ballcalc`.
