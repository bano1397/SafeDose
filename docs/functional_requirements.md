# Functional requirements

Priority labels: **M** = Must have, **S** = Should have, **O** = Optional.

## A. Flow sensor resource manager: `flowsensor` (QNX)
| ID | Requirement | Priority |
|---|---|---|
| FR-A1 | Register `/dev/flow0` with `resmgr_attach` | M |
| FR-A2 | `read()` returns a human-readable line: seq, monotonic ms, flow mL/h, status | M |
| FR-A3 | `devctl(DCMD_SD_GET_SAMPLE)` returns a binary `sd_sample_t` (version, seq, t_ms, flow, flags, crc16) | M |
| FR-A4 | Simulated flow follows a set rate with small bounded noise, at 10 Hz, driven by a QNX timer pulse | M |
| FR-A5 | Fault injection through `write()` text commands: `fault stale`, `fault range`, `fault spike`, `fault corrupt`, `fault flag`, `fault hang`, `clear`. Also a `devctl` equivalent | M |
| FR-A6 | Reject unknown commands with `EINVAL`. Reject oversized writes (>128 bytes) with `E2BIG`. Reject reads past the end correctly | M |
| FR-A7 | Count the open clients and serve several at once | S |
| FR-A8 | Clean exit on SIGTERM: unregister the path, log it | M |
| FR-A9 | slog2 logging of faults and commands | S |

## B. Safety controller: `safedose_ctl` (QNX)
| ID | Requirement | Priority |
|---|---|---|
| FR-B1 | A pure-C state machine module (`sd_state.c`) with the states INITIALIZING, READY, WARNING, SAFE_HOLD, RECOVERY_PENDING, RECOVERY_VALIDATION, AWAITING_ACK, SHUTDOWN | M |
| FR-B2 | A 10 Hz control loop on a timer pulse, at SCHED_FIFO priority. Each cycle reads a sample over devctl and validates it (SR-1 to SR-5) | M |
| FR-B3 | `name_attach("safedose_ctl")` server. Accepts DOSE_START, DOSE_STOP, OPERATOR_ACK, OPERATOR_RESET, GET_STATUS and GET_EVENTS(since). The message types are `_IO_MAX+n` and are checked for size and type | M |
| FR-B4 | Accepts SENSOR_DOWN and SENSOR_UP pulses from the supervisor | M |
| FR-B5 | Event log in a ring buffer (512 entries) plus an append-only file `/tmp/safedose/events.log` | M |
| FR-B6 | Simulated pump output (commanded rate and delivered volume) that goes to 0 in SAFE_HOLD | M |
| FR-B7 | Starts in INITIALIZING and goes to SAFE_HOLD. Never restores READY (SR-12) | M |

## C. Fault supervisor: `safedose_sup` (QNX)
| ID | Requirement | Priority |
|---|---|---|
| FR-C1 | Spawns `flowsensor` and `safedose_ctl` with `posix_spawn` | M |
| FR-C2 | Detects child exit with `waitpid` / SIGCHLD. Detects a hang with a 1 s health check (devctl PING with a timeout) | M |
| FR-C3 | Notifies the controller with SENSOR_DOWN and SENSOR_UP pulses | M |
| FR-C4 | Restart policy with a maximum of 3 in 60 s, exponential backoff, and a SENSOR_UNAVAILABLE latch (SR-10) | M |
| FR-C5 | Restarts the controller if it dies. The controller re-enters safely (SR-12) | S |
| FR-C6 | Accepts KILL_SENSOR, RESTART_SENSOR and RESET_LATCH from the operator, for the demo | M |

## D. Gateway, bridge and dashboard
| ID | Requirement | Priority |
|---|---|---|
| FR-D1 | `safedose_gw` (QNX): a TCP server on guest port 7100. It sends status and events as newline JSON, and forwards a fixed list of commands to the controller, supervisor and `/dev/flow0`. It has no command it cannot map | M |
| FR-D2 | Each command needs a session token, created at startup and passed to the bridge over SSH. The port is reachable only through 127.0.0.1 on the Mac | M |
| FR-D3 | Bridge (Node, on the Mac): connects to the gateway, serves the dashboard, and pushes live state with Server-Sent Events on `127.0.0.1:8787` only | M |
| FR-D4 | Dashboard sections: Overview, Safety State, Sensor Readings, Sensor Health, Controller, Supervisor, Fault Injection, Active Alerts, Decision Log, Incident Timeline, Recovery Status, Test Results | M |
| FR-D5 | The dashboard shows OFFLINE when there is no live QNX data. It never shows stale or fake values as live | M |
| FR-D6 | Safety Incident Replay: step through real events with what happened, the data received, the failed check, the resulting state, and the recovery decision with its reason | M |
| FR-D7 | The Test Results panel loads the latest real report from `artifacts/test_reports/*.json` | S |
| FR-D8 | Scenario runner: a one-click scripted demo sequence (events 1 to 8) made of real commands | S |
| FR-D9 | Optional, advisory-only AI summary of an incident (local or free tier). Off by default, labelled, with no control path | O |

## E. Tooling
| ID | Requirement | Priority |
|---|---|---|
| FR-E1 | `scripts/build.sh` builds all QNX binaries through the `qnx-build` container | M |
| FR-E2 | `scripts/qscp.sh` copies binaries over SSH (`scripts/run_tests.sh` and the deploy step in `demo/DEMO_SETUP.md` use it) | M |
| FR-E3 | `scripts/run_tests.sh` runs host unit tests, QNX unit tests and QNX integration and fault-injection tests, and writes reports | M |
| FR-E4 | `scripts/run_demo.sh` boots or checks the VM, deploys, starts the supervisor, and starts the bridge | M |

## Explicitly excluded from the prototype
- Real hardware and real patient data.
- Drug libraries and multi-channel pumps.
- Formal verification, and any certification claim.
- QNX or Linux timing benchmarks.
- Graphics on QNX.
- Cloud services and user accounts.
- Secpol policies (possible future work).
