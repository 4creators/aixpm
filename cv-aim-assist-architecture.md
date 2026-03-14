# Software Architecture Plan: Computer Vision-Based Aim Assist

## Objective
Design a low-latency, real-time software architecture capable of capturing frames from a DirectX 9 game, processing them through a visual model to identify targets, calculating ballistics/prediction, and simulating mouse movements for aim assistance.

---

## 1. High-Level Architecture
The system is divided into three primary pipelines running asynchronously to maximize throughput and minimize latency:
1. **Capture Pipeline:** Extracts frames from the game.
2. **Inference Pipeline:** Processes frames to detect targets.
3. **Control & Ballistics Pipeline:** Calculates adjustments and sends hardware input.

### Recommended Technology Stack
*   **Language:** C++ (for Capture and Control pipelines due to low-level Windows API access and performance) or Python (if using fast bindings like PyTorch/TensorRT with ctypes for input). A hybrid C++ (Capture/Input) and Python (Inference) via shared memory is also viable.
*   **Inference Engine:** TensorRT (NVIDIA) or ONNX Runtime (CUDA Execution Provider).
*   **Model:** YOLOv8-Nano or YOLOv10-Nano (highly optimized for real-time edge inference).

---

## 2. Component Design

### Component A: Screen Capture (DirectX 9)
**Goal:** Acquire frames at >= 60 FPS with < 2ms latency.

*   **Approach: Kernel-Mode Hooking (KMDF Driver)**
    *   Implement a **Kernel-Mode Driver Framework (KMDF)** driver to hook the DirectX kernel-mode stack (e.g., `win32kbase.sys` or `dxgkrnl.sys`).
    *   Monitor `DxgkPresent` or similar internal kernel calls related to frame presentation.
    *   Directly access the frame buffer in GPU memory or a shared system memory region.
    *   *Pros:* Extremely low latency (sub-2ms), bypasses many user-mode anti-cheat hooks, works in Exclusive Fullscreen mode.
    *   *Cons:* Requires advanced Windows internals knowledge, driver signing (or vulnerable driver exploitation for testing), and carries a high risk of System BSOD if handled incorrectly.

**Recommendation:** Use a KMDF driver to hook the kernel-mode DirectX stack for maximum performance and stealth.

### Component B: Vision & Inference
**Goal:** Detect target bounding boxes and crosshair location within < 10-15ms.

*   **Preprocessing:**
    *   Crop the captured frame to a Region of Interest (ROI) around the center of the screen (e.g., 640x640 or 416x416). Rendering the whole 1080p/1440p screen is unnecessary and too slow.
    *   Convert the image format (e.g., BGRA to RGB) and push it to VRAM as a Tensor.
*   **Model Execution:**
    *   Run a pre-trained and fine-tuned YOLO model via TensorRT.
    *   The model should output bounding boxes for 'Target/Enemy'. Crosshair is dynamic, and requires training of a class for 'Crosshair'. It has its own movement mechanics determined by tank and tank turret movement physics
*   **Post-processing:**
    *   Apply Non-Maximum Suppression (NMS) to filter duplicate boxes.
    *   Select the optimal target (e.g., the target closest to the crosshair).

### Component C: Ballistics & Prediction
**Goal:** Calculate where to shoot based on target movement and game physics.

*   **Target Tracking:**
    *   Maintain state of the target across frames using a **Kalman Filter**. This smooths out detection jitter and provides a velocity vector (Pixels/Second in 2D screen space).
*   **Ballistics Math:**
    *   **Distance Estimation:** Estimate 3D distance based on the height/width of the target's bounding box (requires calibrating known in-game heights to screen pixels).
    *   **Time of Flight (ToF):** $ToF = Distance / ProjectileSpeed$.
    *   **Bullet Drop:** Calculate vertical drop over $ToF$ using the game's gravity constant.
    *   **Deflection/Lead:** $PredictedX = CurrentX + (TargetVelocityX * ToF)$
*   **Output:** Calculate the delta (X, Y offset) between the current crosshair position and the predicted intercept point.

### Component D: Input Simulation (Actuation)
**Goal:** Move the mouse accurately without triggering software-level input blocks.

*   **Standard API (Not Recommended):** `mouse_event` or `SendInput`. Games often block these using DirectInput or raw input hooks.
*   **Driver-Level Input (Recommended - Software):**
    *   Use an intermediary driver (like Interception or a custom signed KMDF driver) that injects HID packets directly into the Windows input stack, making them appear as physical mouse movements.
*   **Hardware Input (Recommended - Hardware):**
    *   Transmit the X/Y deltas over a Serial Port (COM) to an external microcontroller (e.g., Arduino Leonardo or Raspberry Pi Pico).
    *   The microcontroller is flashed to act as a generic USB HID Mouse. It receives the deltas and sends physical hardware interrupts to the PC. This is completely undetectable by software-based anti-cheats scanning for API calls.
*   **Movement Smoothing:**
    *   Implement a **PID Controller** or Bezier curve generation to move the mouse smoothly towards the target delta rather than snapping instantly. Instant snaps trigger server-side heuristic bans.

---

## 3. Data Flow

1.  **DirectX Game** -> renders frame.
2.  **Capture Pipeline (Kernel Driver)** -> hooks presentation call -> copies frame ROI to shared system memory -> notifies user-mode service.
3.  **Inference Pipeline** -> reads ROI from shared memory -> TensorRT YOLO model -> detects Target & Crosshair -> pushes to State Queue.
4.  **Ballistics Engine** -> Kalman Filter tracks state -> calculates Lead/Drop -> outputs `Delta X, Delta Y`.
5.  **Input Controller** -> sends Serial data to external Arduino (HID).
6.  **Arduino (HID)** -> sends hardware mouse movement to PC.

## 4. Risks & Considerations
*   **System Stability:** Kernel-mode operations are sensitive; errors lead to Blue Screen of Death (BSOD).
*   **Driver Detection:** Modern Anti-Cheats (Vanguard, EAC) monitor for unsigned or suspicious drivers. Driver signing or sophisticated manual mapping is required.
*   **Latency:** The total pipeline latency must remain under 20ms. Kernel hooking significantly helps achieve this by reducing the capture overhead to near-zero.
*   **Model Accuracy:** The system is only as good as the YOLO model. Extensive data collection and labeling of the specific game's characters and environments are required.
