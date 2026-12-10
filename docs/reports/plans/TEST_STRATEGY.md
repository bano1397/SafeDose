> Planning document written before implementation (7 Dec 2026). Some paths and names changed during the build; the README and `docs/` describe the final system.

# Test strategy

> Planning document written before implementation. Some names and paths changed during the build; the docs in `docs/` describe the final code.

## Principles
- **Tests run on QNX.** Host runs exist only for speed. Results come from actual runs and are never written by hand. Anything not executed is marked NOT RUN.
- **Every report records:** test ID, purpose, preconditions, steps, expected, actual, PASS/FAIL, and an excerpt of the log.
- **Reports** are machine-generated JSON plus Markdown in `artifacts/test_reports/`, stamped with the date, git commit, QNX version (`uname -a`) and target.

## Levels
| Level | Where | How | IDs |
|---|---|---|---|
| Unit | Mac host (clang) **and** QNX (qcc binary run over ssh) | A minimal C test harness with no dependencies: table-driven tests of `sd_validate`, `sd_state`, `sd_events`, `sd_crc16` and the restart policy. gcov branch coverage on the host. | UT-VAL-*, UT-STATE-*, UT-EVT-*, UT-SUP-* |
| Resource manager | QNX | A shell script, `tests/qnx/rm_tests.sh`, using `ls`, `cat`, `echo` and `sd_cli devctl`. Checks errno for bad writes, concurrent readers, SIGTERM unregistering. | RM-01..RM-10 |
| Integration | QNX | `sd_cli` drives the controller through the real `/dev/flow0` and the supervisor | IT-01..IT-06 |
| Fault injection and recovery | QNX | `tests/qnx/fi_tests.sh` runs the master prompt's Tests 1 to 12. It asserts on the controller's GET_STATUS and event log (state, rule ID, reason) and never on timing values. | FI-01..FI-12 (+FI-13 gateway kill) |
| Regression | QNX + host | `scripts/run_tests.sh all` reruns everything after every fix | REG-* |
| Security | QNX + host | Fuzz-style malformed inputs: random bytes to `/dev/flow0` write, wrong-size IPC messages, bad JSON and tokens to the gateway. Code review checklist (bounds, `snprintf`, permissions). `npm audit` for the frontend. | SEC-01..SEC-06 |
| Dashboard | Mac browser | A manual and scripted checklist covering every control, OFFLINE and reconnect, replay, and widths of 1280, 1920 and 1024. The console must be free of errors. Chrome is driven with the browser tools and screenshots are saved. | DB-01..DB-08 |
| Clean build | Fresh clone in a temporary folder | Follow the README exactly | CB-01 |

## Fault-injection matrix (from the master prompt, mapped)
| Test | Injection | Expected (asserted) |
|---|---|---|
| FI-01 | none, then ACK after validation | READY; DOSE_START accepted |
| FI-02 | `echo "fault stale" > /dev/flow0` | DOSE_START rejected with STALE_DATA (SR-1); then SAFE_HOLD |
| FI-03 | `fault range` | SAFE_HOLD (SR-2), pump output 0 |
| FI-04 | `fault corrupt` | samples discarded; 3 in a row lead to SAFE_HOLD (SR-4); the controller stays up |
| FI-05 | `slay flowsensor` | SENSOR_DOWN event; SAFE_HOLD (SR-8) |
| FI-06 | the supervisor's automatic restart | RECOVERY_PENDING, then VALIDATION; never READY (SR-11) |
| FI-07 | `fault range` during validation | back to SAFE_HOLD; validation count reset |
| FI-08 | 50 valid samples | AWAITING_ACK; DOSE_START still rejected |
| FI-09 | OP_ACK | READY |
| FI-10 | 5 kills in 60 s | 3 or fewer restarts; SENSOR_UNAVAILABLE latch; no loop (SR-10) |
| FI-11 | `slay safedose_ctl` | restarted; SAFE_HOLD, not READY (SR-12) |
| FI-12 | `fault hang` | devctl timeout leads to SAFE_HOLD |
| FI-13 | kill `safedose_gw` | safety state unchanged (SR-13) |

## What we publish (licence section 4.6(i))
- **We publish:** pass/fail counts, state sequences, and the counts of SafeDose's own missed control periods.
- **We do not publish:** QNX scheduling latency, jitter, or any comparison with Linux.
