<p align="center"><img src="docs/img/safedose_logo.png" alt="SafeDose logo" width="420"></p>

# SafeDose: restart is not recovery

A fault-resilient infusion safety controller built on **QNX 8.0**, by Shehar Bano.
QNX Global Hackathon entry, category Robotics & Medical.

> Engineering simulation only. **Not a medical device.** The sensor and the pump are simulated, and everything ran in QEMU, not on hardware.

## For judges: 2-minute path
- **Watch** (video): 1:11 the sensor driver is killed and the system stops at "awaiting operator", never READY by itself; 1:42 the two sensor channels disagree; 2:03 the driver freezes and the watchdog stops the pump.
- **Open**: `qnx/safedose_ctl/main.c` (control, watchdog and server threads, credential check), `qnx/flowsensor/main.c` (the `/dev/flow0` resource manager), `qnx/common/sd_state.c` (the state machine).
- **Proof it ran on QNX**: `artifacts/test_reports/clean_run_7/unit_qnx_run.txt` ends with `uname -a` from the QNX 8.0 guest; `fi_qnx_run.txt` in the same folder shows the 25 fault-injection results.

## Why QNX
On QNX the sensor driver is an ordinary user process, not part of the kernel. When it crashes or freezes, the kernel, the safety controller and the supervisor keep running: the controller stops the pump, and the supervisor kills and restarts the driver. That isolation is what makes "restart, then earn trust back" possible as a design. SafeDose uses QNX's own building blocks for it: a resource manager for the sensor, message passing and pulses between processes, real-time priorities for a watchdog that outranks the control loop, and a priority-inheritance mutex.

Infusion pumps are a real-world case where software faults matter: in the US the FDA has run an infusion pump improvement initiative because of recalls and adverse-event reports, many involving software. SafeDose is a simulation that explores one safety pattern for that problem; it makes no clinical claim.

## The idea
When sensor software in a safety system crashes, restarting it is easy. Trusting it again is the hard part. SafeDose shows a QNX design where:
- the sensor is a real QNX resource manager (`/dev/flow0`) that can be killed, hang, go stale, send out-of-range, spiking or corrupt data, raise a fault flag, or have its two channels disagree;
- a controller validates every sample and stops the pump the moment data cannot be trusted;
- a supervisor restarts failed processes, but only a bounded number of times, and never declares the system safe;
- a restarted driver must pass 50 consecutive valid samples **and** an operator acknowledgement before dosing can resume;
- every decision is logged with the safety rule that made it, and can be replayed in the dashboard.

## What is in the box
| Part | What it is |
|---|---|
| `qnx/flowsensor` | resource manager, simulated two-channel flow sensor, 7 fault modes (stale, range, spike, corrupt, flag, disagree, hang) |
| `qnx/safedose_ctl` | controller: 10 Hz control thread, watchdog thread, message server, PI mutex |
| `qnx/safedose_sup` | supervisor: spawn, crash and hang detection, bounded restart, latch |
| `qnx/safedose_gw` | TCP gateway (loopback only, reached through SSH) with mutual HMAC-SHA256 challenge-response and a command allow-list |
| `qnx/tools/sd_cli.c` | command-line client used by tests and the operator |
| `bridge/` | Node bridge on the Mac (standard library only) |
| `dashboard/` | React dashboard: overview, live monitoring, controls, fault lab, recovery timeline, replay, audit log |

## Architecture
![SafeDose architecture: four QNX processes, the safety controller decides, the Mac only displays](docs/img/architecture.png)

## Screenshots
Frames from the live demo recording (QNX 8.0 guest in QEMU, dashboard on the Mac).

| | |
|---|---|
| ![Overview: awaiting operator ACK after validation](docs/img/01_overview_awaiting_ack.jpg) | ![Recovery timeline after the sensor driver was killed](docs/img/02_recovery_timeline_after_crash.jpg) |
| Start-up: 50/50 samples validated, waiting for the operator (SR-11) | After a driver crash: READY → SAFE_HOLD (SR-8) → recovery → AWAITING_ACK, never READY by itself |
| ![Safe hold on sensor disagreement](docs/img/03_safe_hold_sensor_disagreement.jpg) | ![Audit log filtered to SR-16](docs/img/04_audit_log_sr16.jpg) |
| Channels disagree: safe hold, pump 0 (SR-16) | Audit log filtered by safety rule, exportable as CSV or JSON |

![QNX processes on the guest](docs/img/05_qnx_processes.jpg)
The four SafeDose processes on QNX 8.0, and a live read of the `/dev/flow0` resource manager.

## Tested on QNX (QEMU x86_64)
Seven clean runs from a fresh build passed every suite (`docs/reports/FINAL_TEST_RESULTS.md`, raw output in `artifacts/test_reports/clean_run_1` to `clean_run_7`). Tests were added along the way, so the latest run (run 7, 11 Dec) has more tests than runs 1-4. In run 7 the live demo check needed a second attempt; the first attempt is kept and explained in the results file:

| Suite | Where | Result |
|---|---|---|
| Unit tests built with qcc | QNX 8.0 guest | 52/52 (runs 1-4: 51/51) |
| Fault injection and recovery | QNX 8.0 guest | 25/25 (runs 1-5: 24/24) |
| Gateway protocol and security | Mac client to QNX gateway | 17/17 |
| Demo sequence through the whole stack | Mac to QNX, live | 12/12 |
| Unit tests (same code, cc) | Mac | 52/52 (runs 1-4: 51/51) |
| Bridge tests | Mac | 22/22 (runs 1-5: 21/21) |

## Evidence of QNX use (for reviewers)
| QNX feature | File and function | How to see it |
|---|---|---|
| Resource manager `/dev/flow0` | `qnx/flowsensor/main.c`: `main` (`resmgr_attach`), `io_read`, `io_write`, `io_devctl` | `cat /dev/flow0`, `echo "fault stale" > /dev/flow0` on the guest |
| devctl sample transfer with a kernel timeout | `qnx/safedose_ctl/main.c`: `devctl_tmo`, `control_thread` | FI-01..FI-16 |
| Message passing and pulses | `qnx/safedose_ctl/main.c`: `server_thread`, `handle_pulse`; `qnx/safedose_sup/main.c`: `ctl_pulse`, `handle_msg` | `sd_cli status`, FI-05, FI-22 |
| Timer pulses, `SCHED_FIFO`, priority-inheritance mutex | `qnx/safedose_ctl/main.c`: `control_thread`, `watchdog_thread`, `main` | FI-12 (watchdog) |
| `posix_spawn`, `waitpid`, hang detection | `qnx/safedose_sup/main.c`: `spawn_child`, `reap`, `ping_thread`, `check_hang` | FI-05, FI-06, FI-10, FI-12 |
| Client identity (`ConnectClientInfoExt`) | `qnx/safedose_ctl/main.c`: `handle_pulse`, `sender_is_root`; `qnx/safedose_sup/main.c`: `sender_is_root` | FI-22 (pulses only from the supervisor), FI-23 (only root may dose, ACK or kill) |
| slog2 | `qnx/common/sd_log.c` | `slog2info -b safedose_ctl` |
| Design mistakes found by testing on QNX | `docs/QNX_IMPLEMENTATION.md` | the failing runs kept in `artifacts/test_reports/` |

## Quick start
### Without QNX (Mac or Linux, Node 18+ and a C compiler)
```bash
cc -std=c99 -Wall -Wextra -Werror -o unit_tests tests/unit/test_main.c qnx/common/sd_crc16.c qnx/common/sd_names.c qnx/common/sd_state.c qnx/common/sd_validate.c qnx/common/sd_events.c qnx/common/sd_policy.c qnx/common/sd_sha256.c && ./unit_tests
(cd bridge && node --test)
(cd dashboard && npm ci && npm run build)
```

### With QNX
Prerequisites, which are not part of this repository:
- QNX SDP 8.0, installed under your own QNX licence (step-by-step set-up, with scripts in `tools/`: `docs/QNX_SETUP.md`);
- a Docker container named `qnx-build` with the SDP at `/work/qnx800` and this repository at `/work/SafeDose` (used by `scripts/build.sh`);
- a QNX 8.0 x86_64 QEMU image built with `mkqnximage`, with SSH forwarded to `127.0.0.1:2222` and a key that `scripts/qssh.sh` can use.

The gateway creates a random token on the guest at start-up; the bridge reads it over SSH, so no secret is stored in the repository. Then (details in `docs/BUILD_AND_RUN.md`):
```bash
(cd dashboard && npm install)
scripts/build.sh          # build all QNX programs in the qnx-build container
scripts/run_tests.sh      # full regression on the QNX guest
scripts/run_demo.sh       # start QNX stack, tunnel, bridge and dashboard
```

## Documentation
`docs/ARCHITECTURE.md`, `docs/SAFETY_DESIGN.md`, `docs/safety_requirements.md`, `docs/STATE_MACHINE.md`, `docs/QNX_IMPLEMENTATION.md`, `docs/COMMUNICATION_PROTOCOL.md`, `docs/BUILD_AND_RUN.md`, `docs/TESTING.md`, `docs/SECURITY_REVIEW.md`, `docs/KNOWN_LIMITATIONS.md`, `docs/TROUBLESHOOTING.md`. Audit and test reports, and the original plans, are in `docs/reports/`.

## Licence
Apache-2.0. QNX SDP itself is not included and is used under its own free non-commercial licence; this repository publishes no QNX performance figures.
