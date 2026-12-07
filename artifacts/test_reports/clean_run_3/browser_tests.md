# Clean run 3: live browser tests (2026-12-07, about 15:25 to 15:31 PKT)

Environment: the dashboard at http://127.0.0.1:5173 in the Claude desktop browser pane, on the live stack (bridge, then the SSH tunnel, then the QNX gateway, then QNX processes).
Method: real clicks on the dashboard's own buttons, driven by script in the page. State was read back from /api/state, which relays the QNX status, and checked against the QNX `events.log` and `slog2info`.

| Control | Before | After | Recovery |
|---|---|---|---|
| Stale data | READY, pump 50 mL/h | SAFE_HOLD, pump 0, SR-1 STALE_DATA | Clear fault, then AWAITING_ACK (SR-11) |
| Out of range | READY | SAFE_HOLD, SR-2 OUT_OF_RANGE | AWAITING_ACK |
| Spike | READY | SAFE_HOLD, SR-3 IMPLAUSIBLE_CHANGE | AWAITING_ACK |
| Corrupt frame | READY | SAFE_HOLD, SR-4 CORRUPT_DATA | AWAITING_ACK |
| Occlusion flag | READY | SAFE_HOLD, SR-5 SENSOR_FLAG | AWAITING_ACK |
| Sensor disagreement | READY | SAFE_HOLD, SR-16 SENSOR_DISAGREE | AWAITING_ACK |
| Kill controller | READY | no status while the controller is down | restarted, then AWAITING_ACK (never READY) |
| Kill sensor driver | READY | SAFE_HOLD, SR-8 SENSOR_IO | AWAITING_ACK |
| Hung driver | READY | SAFE_HOLD, SR-8 SENSOR_DOWN | supervisor killed and restarted the driver, then AWAITING_ACK |
| Kill sensor 3 times in 60 s | - | 3rd kill: SAFE_HOLD, latched=1 | Reset restart latch, then AWAITING_ACK, latched=0, latch file removed |
| Start dose before ACK | AWAITING_ACK | REJECTED (NOT_READY) | - |
| Start dose when READY | READY | ACCEPTED, pump 50 mL/h | - |
| Start dose while infusing | infusing | REJECTED (ALREADY_INFUSING) | - |
| Stop infusion | infusing | pump 0, DOSE_STOPPED | - |
| Rate 600 / 0, VTBI 2000 | - | Start button disabled in the form (client side). QNX-side rejection is covered by SEC-07. | - |
| Live Monitoring | - | chart, validation 50/50, rejected-by-type table, cycle counters | - |
| Recovery Timeline | - | state bands and the table of state changes with rules | - |
| Audit Log filters | 216 events | rule SR-16 gives 6 rows; type LATCH_CLEARED gives 1 | - |
| Export CSV | - | 216 rows, 0 cells starting with = + - @ | - |
| Export JSON | - | valid JSON, 216 events | - |
| Incident Replay | - | 7 recordings listed; slider scrubbed 0 to 1436; states follow the recorded sequence; the slider clamps past the end | - |
| Analyst (Summarise button and API) | AWAITING_ACK | state, doses and latch unchanged. A text injection attempt was rejected (400: only event ids are accepted). The summary was partly wrong: it said "ready to accept new dose requests" while the state was AWAITING_ACK, and it mixed two controller runs (limitation 14). | - |

QNX cross-check: `events.log` contains SENSOR_DISAGREE, STALE_DATA, OUT_OF_RANGE, IMPLAUSIBLE_CHANGE, CORRUPT_DATA, SENSOR_FLAG, SENSOR_UNAVAILABLE, LATCH_CLEARED, ALREADY_INFUSING and NOT_READY. slog2 shows the controller's state changes. `/dev/flow0` is mode 0600.
Not tested: other browsers, touch devices, keyboard-only navigation.
