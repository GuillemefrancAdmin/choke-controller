# Failsafe Watchdog Mechanism

The Slave node includes a critical safety feature: a **Loss-of-Signal (LOS) Failsafe**. This ensures that if wireless communication is lost, the hardware (servo and actuator) defaults to a known "safe" state to prevent damage or unintended operation.

## 1. Objective
To protect the mechanical components from being stuck in an active/energized state when the controller (Master) is no longer reachable due to RF interference, battery failure, or distance.

## 2. Logic Flow

### A. Initialization Phase
*   A hardware-based timer (Watchdog Timer) is initialized upon boot.
*   The timer is configured with a period of **2000ms** (`FAILSAFE_TIMEOUT_MS`).
*   An Interrupt Service Routine (**ISR**) is attached to the timer overflow event.
*   The `failsafe_active` flag is set to `false`.

### B. Normal Operation (Link Active)
1.  Every time a valid `ControlPacket` is received via ESP-NOW:
    *   The hardware timer is reset/restarted.
    *   The `failsafe_reset()` function is called.
    *   The `failsafe_active` flag remains `false`.
2.  As long as packets arrive at least once every 2 seconds, the system operates normally.

### C. Failsafe Trigger (Link Lost)
1.  If no valid packet is received for a duration exceeding **2000ms**:
    *   The hardware timer interrupt triggers the `on_watchdog_timeout` ISR.
    *   The ISR sets the `failsafe_active` flag to `true`.
2.  The main loop detects `failsafe_active == true`:
    *   **Action 1 (Servo)**: The servo is immediately commanded to move to the **CHOKE_OFF** position (`0°`). This ensures the choke mechanism is disengaged/unlocked.
    *   **Action 2 (Visual Alert)**: An Error LED (GPIO 21) begins blinking at a frequency of **2Hz** (500ms ON / 500ms OFF).

### D. Recovery Phase (Link Restored)
1.  When the Master node regains connection and sends a valid packet:
    *   The `failsafe_reset()` function is called.
    *   The hardware timer is reset to its full 2s count.
    *   The `failsafe_active` flag is cleared (`false`).
    *   The Error LED returns to its normal state (OFF).
    *   The system resumes following the latest received commands.

## 3. Hardware Implementation Requirements
*   **Timer Type**: Must use a hardware-level timer/counter capable of precise millisecond interrupts.
*   **Interrupt Priority**: The watchdog ISR should have high priority to ensure it executes even if the main loop is busy with PWM or relay switching.
*   **Safe State Definition**: The `CHOKE_OFF` position must be mechanically defined as the "unlocked" or "least energetic" state for the specific application.

## 4. Summary of Parameters
| Parameter | Value | Description |
| :--- | :--- | :--- |
| `FAILSAFE_TIMEOUT_MS` | 2000 ms | Time window before trigger. |
| `ERROR_LED_FAILSAFE_HZ` | 2 Hz | Blink rate during fault. |
| `SAFE_POSITION` | CHOKE_OFF (0°) | The target servo position on failure. |
