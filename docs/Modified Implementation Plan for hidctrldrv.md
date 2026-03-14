# Component D (Hardware): hidctrldrv (Bidirectional Hardware Actuator) Modified Implementation Plan

## Overview
A microcontroller or Single Board Computer (SBC) firmware and host-side communication service that acts as a bidirectional bridge. It injects hardware-level HID commands (mouse, keyboard, gamepads) into the Windows host, making them indistinguishable from physical peripherals. Concurrently, it captures raw inputs from actual physical controllers plugged into it and streams them back to the WSL2 `ballcalc` engine to enable human override and feedback loops.

## Steps
1. **Hardware Selection & Setup:** Choose an appropriate microcontroller (e.g., Raspberry Pi Pico, STM32, Arduino Leonardo) or SBC with USB OTG (On-The-Go) support capable of running as a USB composite device (Mouse, Keyboard, Gamepad).
2. **USB Composite Device Firmware:**
    - Develop firmware to present standard, commercial-grade HID descriptors for a mouse, keyboard, and game controller to evade peripheral-based anti-cheat checks.
3. **Downstream Communication (WSL2 -> Hardware):**
    - Implement a high-speed serial (UART) or network (Ethernet/Wi-Fi if using an SBC) listener on the hardware.
    - Parse incoming control streams (calculated multi-modal trajectories) originating from the `ballcalc` component.
    - Translate these trajectories into precise USB HID reports and send them to the Windows host.
4. **Upstream Communication (Hardware -> WSL2):**
    - Implement USB Host capabilities on the hardware (or pass-through logic) to accept connections from the user's physical mouse, keyboard, and gamepad.
    - Capture raw input events from these physical devices before they reach the PC.
    - Stream these raw input events upstream over the serial/network link back to the `ballcalc` component for processing, blending, or overriding AI behavior.
5. **Fail-Safe & Pass-Through Logic:** 
    - Implement a low-latency pass-through mode so that if the AI engine is paused or crashes, the user's physical inputs are routed directly to the PC without delay.
6. **Latency Optimization:** Profile and optimize both upstream and downstream data paths to ensure sub-millisecond latency, preserving competitive gaming performance.