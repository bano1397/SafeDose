# State machine

Source: `qnx/common/sd_state.c`. Pure C with no OS calls, so the same code is unit-tested on the Mac and on QNX.

## States

| State | Pump output | Dose requests | Meaning |
|---|---|---|---|
| INITIALIZING | 0 | rejected | process just started |
| SAFE_HOLD | 0 | rejected | sensor data cannot be trusted; waiting for a valid sample |
| RECOVERY_PENDING | 0 | rejected | a valid sample arrived; recovery may begin |
| RECOVERY_VALIDATION | 0 | rejected | counting consecutive valid samples (default 50) |
| AWAITING_ACK | 0 | rejected | validation passed; operator must acknowledge |
| READY | the requested rate while infusing | accepted if limits pass | normal operation |
| WARNING | 0 (SR-7) | rejected | a single soft fault (stale under 1 s, one spike, under 3 corrupt) |
| SHUTDOWN | 0 | rejected | controller stopping |

## Transitions

```
INITIALIZING --start (SR-12)--> SAFE_HOLD
SAFE_HOLD --valid sample, sensor up, not latched--> RECOVERY_PENDING
SAFE_HOLD --SENSOR_UP pulse, not latched--> RECOVERY_PENDING
RECOVERY_PENDING --valid sample--> RECOVERY_VALIDATION        (valid_run = 1)
RECOVERY_PENDING --invalid sample--> SAFE_HOLD
RECOVERY_VALIDATION --valid sample x50--> AWAITING_ACK        (SR-11)
RECOVERY_VALIDATION --any invalid sample--> SAFE_HOLD         (count reset)
AWAITING_ACK --operator ACK with fresh data--> READY          (SR-11)
AWAITING_ACK --any invalid sample--> SAFE_HOLD
READY --stale (<1 s) | spike (<3 in 2 s) | corrupt (<3 in a row)--> WARNING
READY|WARNING --range | flag | disagree | I/O | stale >= 1 s | 3 spikes | 3 corrupt--> SAFE_HOLD
WARNING --10 clean samples--> READY   (infusion does NOT resume, SR-7)
any --SENSOR_DOWN pulse (SR-8)--> SAFE_HOLD
any --SENSOR_UNAVAILABLE pulse (SR-10)--> SAFE_HOLD, latched
latched --LATCH_CLEARED pulse--> stays SAFE_HOLD until a valid sample after the new driver registers
any --SIGTERM--> SHUTDOWN
```

There is no edge from SAFE_HOLD, RECOVERY_PENDING or RECOVERY_VALIDATION to READY. The only way into READY from recovery is through AWAITING_ACK and an operator ACK. This is the core claim: **restart is not recovery**.

## Every transition is an event
`set_state()` emits one `STATE_CHANGE` event with the from-state, to-state, reason code and SR rule number. The controller appends it to `/data/safedose/events.log` as one JSON line (SR-14, SR-15).

## Verified by
- Unit tests UT-STATE-01..23 (host and QNX; UT-STATE-23 checks low-rate dose accounting). UT-STATE-22 is a random property test of 200,000 inputs that checks the pump is never on outside READY and READY is never entered without an ACK.
- Fault-injection tests FI-01..FI-17 on QNX (see `TESTING.md`).
