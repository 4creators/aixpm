# Implementation Plan for Zero-Copy Windows-WSL2 Analysis and Control Architecture

Based on the highly optimized, zero-copy GPU VRAM architecture discussed, the project requires a significant paradigm shift. The old architecture relied on risky DirectX hooking and CPU-side memory copies. The new architecture leverages **GPU Paravirtualization (GPU-PV)** and **WSL2** to share the display buffer directly within the physical VRAM of GPU, achieving near-zero latency.

---

## 1. High-Level Architecture: Zero-Copy WSL2 Bridge
We create virtual Windows display and instruct OS into cloning the physical display buffer into a virtual WDDM driver's GPU memory. This memory is shared directly with a Linux WSL2 instance using Hyper-V's VMBus and the `dxgkrnl` driver. The AI runs in WSL2 and reads the pixels straight from the VRAM chips. 

After AI analysis data are passed to the control trajectory engine (`ballcalc`), which is designed as a generalized action controller. It processes image analysis results, ballistic calculations, and optionally accepts commands from an external **AI World Model** capable of autonomous gameplay. `ballcalc` calculates multi-modal device trajectories (mouse, keyboard, gamepads) and continuously updates them. 

Additionally, a bidirectional feedback loop is established: User input from connected hardware game controllers is captured via `hidctrldrv` (Microcontroller or SBC) and passed back to the WSL2 engine. This allows user inputs to override, augment, or control different functions of the AI system seamlessly. Final actuation results are sent to the hardware controller for resending in HID format to the Windows host via USB connection.

---

## 2. Updated Component Definitions

### Component A: `capdrv` (Windows Kernel-Mode WDDM Driver)
*   **Role:** Virtual Display & VRAM Exporter (Host Side).
*   **Logic:**
    *   Implements an Indirect Display Driver (IDD) / WDDM Miniport.
    *   Registers a virtual monitor via EDID. Windows is set to "Clone" the physical display to this virtual monitor.
    *   Allocates a GPU-visible, cross-partition shared buffer (`D3D11_RESOURCE_MISC_SHARED_NTHANDLE`).
    *   Exports an **NT Handle** and a **GPU Sync Fence**.
    *   Uses **Hyper-V VMBus (KVP Exchange)** to transmit this NT Handle and GPU Sync Fence to the WSL2 guest.

### Component B: `wslbridge` (NEW - Linux Kernel Module / C++ Bridge)
*   **Role:** VRAM Importer (Guest Side).
*   **Logic:**
    *   A Linux Kernel Module (LKM) acting as a VMBus Consumer that listens for the NT Handle sent by `capdrv`.
    *   Interfaces with WSL2's `/dev/dxg` (`dxgkrnl`) using IOCTLs (`D3DKMT_OPENOBJECTFROMNTHANDLE` and `D3DKMT_MAPCONTEXTALLOCATION`).
    *   Maps the host's physical GPU VRAM into the WSL2 guest's GPU Virtual Address (GPUVA) space.
    *   Provides this GPUVA and fence sync signals to the user-space AI engine.

### Component C: `infeng` (Vision & Inference Engine - WSL2)
*   **Role:** Zero-Copy Vision AI Analysis.
*   **Logic:**
    *   Runs in **native runtime** inside WSL2.
    *   Uses the **CUDA External Memory API** or similar mechanism to import the raw GPUVA pointer provided by `wslbridge`.
    *   Wraps the raw VRAM address directly into a `runtime.Tensor`. No data is copied from GPU to CPU; Runtime reads the cloned monitor buffer straight from the GPU VRAM.
    *   Executes Vision AI inference and outputs target coordinates.

### Component D: `ballcalc` (Action Control Engine)
*   **Role:** Multi-modal trajectory calculation, external AI integration, and universal control hub.
*   **Logic:**
    *   Runs in WSL2, acting as a universal control hub. It takes tensor output from `infeng` to calculate required results, but also exposes an optional entry point for an external **AI World Model** to inject upon user command full autonomous gameplay commands (mouse, keyboard, controller).
    *   It calculates humanized or God Mode multi-modal device trajectories and continuously updates them.
    *   It transmits comprehensive control streams (e.g., via a local network socket or serial pass-through) downstream to `hidctrldrv`.
    *   It receives upstream physical user inputs from `hidctrldrv` to trigger functions, start or pause the AI, or blend human and AI inputs on the fly.

### Component E: `hidctrldrv` (Bidirectional Hardware Actuator)
*   **Role:** Bidirectional hardware HID spoofing and physical input capture.
*   **Logic:**
    *   Runs on a connected Microcontroller or SBC (e.g., Raspberry Pi Pico, STM32).
    *   Injects hardware HID movements/keystrokes into the Windows host based on the downstream control streams from `ballcalc`.
    *   **Bidirectional Feedback:** Captures physical user inputs (from a real mouse/keyboard/gamepad plugged into the controller) and streams them back upstream to `ballcalc`.