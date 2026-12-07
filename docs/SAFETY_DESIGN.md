# Safety design

SafeDose is an engineering simulation, not a medical device. The aim is to show a pattern: how a safety controller on QNX should behave when the software around it fails.

## The problem
An infusion pump controller depends on sensor software. That software can crash, hang, return stale values, return corrupt values, or return plausible but wrong values. A common reflex is "restart the driver and carry on". SafeDose shows why that is not enough: the restarted driver has to earn trust again before therapy continues, and a person has to agree.

## Hazards and the rule that handles each

| Hazard | Detection | Rule | Response | Test |
|---|---|---|---|---|
| Frozen sensor (stale data) | sample age > 300 ms | SR-1 | WARNING, SAFE_HOLD after 1 s | FI-02 |
| Impossible reading | outside 0 to 999.9 mL/h | SR-2 | SAFE_HOLD | FI-03 |
| Implausible jumps | change > 50 mL/h per sample | SR-3 | WARNING; 3 in 2 s give SAFE_HOLD | FI-16 |
| Corrupt sample | CRC, size, version, sequence | SR-4 | discard; 3 in a row give SAFE_HOLD | FI-04 |
| Occlusion reported by sensor | status flag | SR-5 | SAFE_HOLD | FI-15 |
| Unsafe request | rate 0.1 to 500 mL/h, VTBI 0.1 to 1000 mL | SR-6 | rejected with reason | SEC-07, unit tests |
| Doubtful measurement | WARNING state | SR-7 | pump 0, no automatic resume | unit tests |
| Driver crash | devctl error, supervisor pulse | SR-8 | SAFE_HOLD | FI-05 |
| Driver hang (communication loss) | watchdog 300 ms; supervisor PING 500 ms | SR-8, SR-17 | SAFE_HOLD, driver killed and restarted | FI-12 |
| Restart storm | more than 3 failures in 60 s | SR-10 | latch SENSOR_UNAVAILABLE; operator reset needed | FI-10, FI-10b |
| Trusting a restarted driver too soon | recovery path | SR-11 | 50 valid samples, then operator ACK | FI-06..FI-09 |
| Controller crash | supervisor `waitpid` | SR-12 | restart in SAFE_HOLD, never READY | FI-11 |
| Dashboard or network failure | gateway is outside the safety path | SR-13 | no change | FI-13 |
| Supervisor dies | controller checks that its parent is alive | SR-18 | pump 0, latch, exit; sensor exits | FI-20 |
| Controller dies while infusing (also during a frozen sensor) | sensor-side 300 ms target lease | SR-18 | target 0 | FI-11b, FI-21 |
| Fake safety pulse from another process | sender identity check | SR-10 | ignored | FI-22 |
| Channel A and B disagree | max(5 mL/h, 10 %) | SR-16 | SAFE_HOLD | FI-14 |

## Defence in depth
1. Validation of every sample, in a fixed order, with the first failure reported.
2. The state machine allows the pump only in READY.
3. A watchdog thread outside the control loop.
4. A supervisor process outside the controller, with bounded restarts.
5. An operator in the loop for every return to therapy.
6. An append-only audit log with the rule number for every decision.

## What the AI analyst may do
The optional incident analyst runs only on a local Ollama model on the Mac. It reads recorded events and writes a plain-English summary labelled "advisory". It has no access to the command endpoint, so it cannot start, stop or approve anything (SR-0).

## Limits of this design
See `KNOWN_LIMITATIONS.md`.
