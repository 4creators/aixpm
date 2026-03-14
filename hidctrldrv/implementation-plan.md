# Component D: hidctrldrv (Input Simulation / HID Controller) Implementation Plan

## Overview
Send HID mouse movement commands via a microcontroller (e.g., STM32F4*** or Raspberry Pi 3B+) to simulate physical hardware input.
Use this controller to pass through existing mouse Logitech G502 traffic to PC as well and ovverride it during aiming.

## Steps
1. **Microcontroller Firmware:**
    - Develop a C++ (STM32F4*** or Raspberry Pi 3B+) project that implements a Logitech G502 USB HID Mouse profile.
    - Implement a serial listener to receive (X, Y) deltas from the PC.
2. **PC-Side Controller:**
    - Implement a C++ service that opens the Serial Port (COM) to communicate with the Arduino.
    - Handle packet framing and error checking for reliable data transmission.
3. **Movement Execution:**
    - Receive deltas from `ballcalc`.
    - Translate deltas into HID-compatible movement packets.
    - Calculate movement which is realistically human like.
4. **Security/Stealth:**
    - Ensure the Arduino's HID descriptor matches a common commercial mouse to evade peripheral-based detection.
