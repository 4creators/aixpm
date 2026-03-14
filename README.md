# AIXPM: AI eXperience & Performance Manager

AIXPM is an advanced, ultra-low-latency framework designed for real-time computer vision analysis and autonomous device control. By bridging Windows and WSL2 (Windows Subsystem for Linux) through GPU Paravirtualization (GPU-PV), it achieves zero-copy inference directly from GPU VRAM.

## Architecture

The project shifts away from traditional CPU-bound screen capture and hooking methods, utilizing a native hardware-accelerated pipeline:

1.  **capdrv (Windows Host WDDM Driver):** An Indirect Display Driver that clones the physical monitor directly into a shared GPU VRAM buffer. It exports an NT Handle via Hyper-V VMBus.
2.  **wslbridge (Linux Kernel Module):** A VMBus consumer in WSL2 that imports the NT Handle and maps the physical VRAM into the guest's GPU Virtual Address (GPUVA) space using `dxgkrnl`.
3.  **infeng (Vision AI Engine):** A high-performance native AI runtime in WSL2 that wraps the VRAM pointer into a Tensor without copying memory, performing real-time inference (e.g., YOLO).
4.  **ballcalc (Action Control Engine):** A multi-modal trajectory generator that translates AI data and external World Model commands into humanized or highly optimized HID movements.
5.  **hidctrldrv (Hardware Actuator):** A bidirectional microcontroller/SBC bridge that injects HID spoofed commands into Windows while passing through and capturing physical user controller inputs.

## Documentation

Detailed architectural and implementation plans are located in the `docs/` directory:
*   [Overall Architecture](docs/Implementation%20Plan%20for%20Zero-Copy%20Windows-WSL2%20Analysis%20and%20Control%20Architecture.md)
*   [capdrv Plan](docs/Modified%20Implementation%20Plan%20for%20capdrv.md)
*   [wslbridge Plan](docs/Modified%20Implementation%20Plan%20for%20wslbridge.md)
*   [infeng Plan](docs/Modified%20Implementation%20Plan%20for%20infeng.md)
*   [ballcalc Plan](docs/Modified%20Implementation%20Plan%20for%20ballcalc.md)
*   [hidctrldrv Plan](docs/Modified%20Implementation%20Plan%20for%20hidctrldrv.md)

## License
This project is licensed under the MIT License.
