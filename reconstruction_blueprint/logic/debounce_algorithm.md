# Debounce Algorithm Specification

To ensure reliable operation in electrically noisy environments (e.g., near motors or relays), all digital inputs on the Master node use a software-based debouncing algorithm.

## 1. Objective
Prevent "chatter" or rapid, false state transitions caused by mechanical bouncing of switches during physical actuation.

## 2. Algorithm Details
The implementation uses a **multi-sample verification** approach.

### Parameters
*   **Sampling Interval ($T_{sample}$)**: 1ms. The algorithm checks the pin state at fixed intervals.
*   **Threshold ($N_{samples}$)**: 20 samples. A state change is only considered valid if it remains stable for 20 consecutive samples.

### Logic Flow
For every GPIO pin being monitored (Choke Switch, Actuator UP, Actuator DOWN):

1.  **Start Sampling**: Read the current digital state of the GPIO pin.
2.  **Count Consecutive Matches**:
    *   Initialize a counter `stable_count = 0`.
    *   In a loop running for $N_{samples} \times 2$ iterations (to allow for potential bouncing back):
        *   Read the pin state.
        *   If `current_reading == target_state` (the state we are looking for, e.g., LOW/Closed):
            *   Increment `stable_count`.
        *   Else (the reading bounced):
            *   Reset `stable_count = 0`.
    *   **Decision**:
        *   If `stable_count >= N_{samples}`, the state transition is **Validated**. Return `true` for the target state.
        *   Otherwise, the state transition is **Rejected** as noise/bounce. Return `false`.

### Complexity Analysis
*   **Time Complexity**: $O(N)$, where $N$ is the number of samples required for validation.
*   **Latency**: The total time from actual physical change to software detection is approximately $N \times T_{sample}$ (in this case, 20ms). This is a deliberate trade-off to prioritize stability over absolute speed.

## 3. Implementation Note for Porting
When porting to a different microcontroller:
*   If the new hardware has a built-in hardware debouncer or a much faster clock, you may adjust $N_{samples}$ or $T_{sample}$, but ensure the total debounce time remains around **20ms** to prevent rapid state switching in the transmission burst logic.
