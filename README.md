<p align="center"><img src="docs/img/safedose_logo.png" alt="SafeDose logo" width="420"></p>

# SafeDose: restart is not recovery

A fault-resilient infusion safety controller built on **QNX 8.0**, by Shehar Bano.
QNX Global Hackathon entry, category Robotics & Medical.

> Engineering simulation only. **Not a medical device.** The sensor and the pump are simulated, and everything ran in QEMU, not on hardware.

## The idea
When sensor software in a safety system crashes, restarting it is easy. Trusting it again is the hard part. SafeDose shows a QNX design where:
- the sensor is a real QNX resource manager (`/dev/flow0`) that can crash, hang, freeze, lie or disagree with itself;
- a controller validates every sample and stops the pump the moment data cannot be trusted;
- a supervisor restarts failed processes, but only a bounded number of times, and never declares the system safe;
- a restarted driver must pass 50 consecutive valid samples **and** an operator acknowledgement before dosing can resume;
- every decision is logged with the safety rule that made it, and can be replayed in the dashboard.

## What is in the box
| Part | What it is |
|---|---|
| `qnx/flowsensor` | resource manager, simulated two-channel flow sensor, 8 fault modes |
| `qnx/safedose_ctl` | controller: 10 Hz control thread, watchdog thread, message server, PI mutex |
| `qnx/safedose_sup` | supervisor: spawn, crash and hang detection, bounded restart, latch |
| `qnx/safedose_gw` | TCP gateway (loopback only, reached through SSH) with mutual HMAC-SHA256 challenge-response and a command allow-list |
| `qnx/tools/sd_cli.c` | command-line client used by tests and the operator |
| `bridge/` | Node bridge on the Mac (standard library only) |
| `dashboard/` | React dashboard: overview, live monitoring, controls, fault lab, recovery timeline, replay, audit log |

## Tested on QNX (QEMU x86_64)
Four clean runs from a fresh build gave identical results (`FINAL_TEST_RESULTS.md`, raw output in `artifacts/test_reports/clean_run_1` to `clean_run_4`):

| Suite | Where | Result |
|---|---|---|
| Unit tests built with qcc | QNX 8.0 guest | 51/51 |
| Fault injection and recovery | QNX 8.0 guest | 24/24 |
| Gateway protocol and security | Mac client to QNX gateway | 17/17 |
| Demo sequence through the whole stack | Mac to QNX, live | 12/12 |
| Unit tests (same code, cc) / bridge tests | Mac | 51/51 / 21/21 |

## Evidence of QNX use (for reviewers)
| QNX feature | File and function | How to see it |
|---|---|---|
| Resource manager `/dev/flow0` | `qnx/flowsensor/main.c`: `main` (`resmgr_attach`), `io_read`, `io_write`, `io_devctl` | `cat /dev/flow0`, `echo "fault stale" > /dev/flow0` on the guest |
| devctl sample transfer with a kernel timeout | `qnx/safedose_ctl/main.c`: `devctl_tmo`, `control_thread` | FI-01..FI-16 |
| Message passing and pulses | `safedose_ctl/main.c`: `server_thread`, `handle_pulse`; `safedose_sup/main.c`: `ctl_pulse`, `handle_msg` | `sd_cli status`, FI-05, FI-22 |
| Timer pulses, `SCHED_FIFO`, priority-inheritance mutex | `safedose_ctl/main.c`: `control_thread`, `watchdog_thread`, `main` | FI-12 (watchdog) |
| `posix_spawn`, `waitpid`, hang detection | `qnx/safedose_sup/main.c`: `spawn_child`, `reap`, `ping_thread`, `check_hang` | FI-05, FI-06, FI-10, FI-12 |
| Client identity (`ConnectClientInfoExt`) | `safedose_ctl/main.c`: `handle_pulse` | FI-22 |
| slog2 | `qnx/common/sd_log.c` | `slog2info -b safedose_ctl` |
| Design mistakes found by testing on QNX | `docs/QNX_IMPLEMENTATION.md` | the failing runs kept in `artifacts/test_reports/` |

## Quick start
See `docs/BUILD_AND_RUN.md`. In short:
```bash
scripts/build.sh          # build all QNX programs in the qnx-build container
scripts/run_tests.sh      # full regression on the QNX guest
scripts/run_demo.sh       # start QNX stack, tunnel, bridge and dashboard
```

## Documentation
`docs/ARCHITECTURE.md`, `docs/SAFETY_DESIGN.md`, `docs/safety_requirements.md`, `docs/STATE_MACHINE.md`, `docs/QNX_IMPLEMENTATION.md`, `docs/COMMUNICATION_PROTOCOL.md`, `docs/BUILD_AND_RUN.md`, `docs/TESTING.md`, `docs/SECURITY_REVIEW.md`, `docs/KNOWN_LIMITATIONS.md`, `docs/TROUBLESHOOTING.md`.

## Licence
Apache-2.0. QNX SDP itself is not included and is used under its own free non-commercial licence; this repository publishes no QNX performance figures.
