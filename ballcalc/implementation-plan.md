# Component C: ballistics-calc (Ballistics & Prediction) Implementation Plan

## Overview
A C++ or Python component to calculate the necessary mouse offsets based on target movement and projectile physics.

## Steps
1. **Target Tracking:** Implement a Kalman Filter to track the detected target across frames and estimate its velocity.
2. **Game Physics Calibration:** Determine projectile speed and gravity constants for the specific game.
3. **Prediction Logic:**
    - Calculate Time of Flight (ToF) based on estimated distance.
    - Calculate lead (horizontal) and drop (vertical) compensation.
    - Output the required pixel delta (X, Y) to align the crosshair with the predicted impact point.
4. **Smoothing:** Implement a PID controller or Bezier curve logic to ensure movements are fluid and human-like.
5. **Communication:** Send the calculated deltas to the `hid-ctrl` component.
