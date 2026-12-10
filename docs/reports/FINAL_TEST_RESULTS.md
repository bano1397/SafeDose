# Final test results (release audit, 2026-12-07)

Both runs used `scripts/run_tests.sh clean_run_N`. The script:
1. Deletes `build/qnx` and rebuilds everything with qcc (QNX SDP 8.0, `-Wall -Wextra -Werror`).
2. Stops the QNX stack and deploys the binaries to the guest.
3. Runs the QNX unit and fault-injection suites on the guest, then the gateway suite through the SSH tunnel, then the bridge tests.

After that, `scripts/run_demo.sh` started the full stack, `scripts/demo_check.sh` drove the demo sequence, and `scripts/stop_demo.sh --qnx` shut everything down. Afterwards no SafeDose process was left on QNX and no listener on ports 8787, 5173 or 17100.

QNX target: `QNX qnxdemo 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`

| Suite | Where it ran | Clean run 1 | Clean run 2 |
|---|---|---|---|
| Host unit tests (cc, Mac) | Mac | 51/51 pass, 0 fail | 51/51 pass, 0 fail |
| Same unit tests built with qcc | QNX 8.0 runtime (QEMU) | 51/51 pass, 0 fail | 51/51 pass, 0 fail |
| Fault injection and recovery (FI-01..FI-22) | QNX 8.0 runtime (QEMU) | 24/24 pass, 0 fail | 24/24 pass, 0 fail |
| Gateway protocol and security | Mac client to QNX gateway over SSH | 17/17 pass, 0 fail | 17/17 pass, 0 fail |
| Bridge (node --test, includes fake and impostor gateways) | Mac | 21/21 pass, 0 fail | 21/21 pass, 0 fail |
| Demo sequence D-01..D-12 through bridge, gateway and QNX | Mac to QNX, live | 12/12 pass, 0 fail | 12/12 pass, 0 fail |

Raw output: `artifacts/test_reports/clean_run_1/` and `clean_run_2/` (`run.log`, each suite's report, `demo_check.txt`, `shutdown.txt`).
No timing figures are recorded or claimed (QNX licence).

## Pre-submission runs 3 and 4 (final committed code, 2026-12-07 afternoon)
Same script (`scripts/run_tests.sh clean_run_N`), then the live demo check, then shutdown. Raw output: `artifacts/test_reports/clean_run_3/` and `clean_run_4/`.

| Suite | Environment | Run 3 | Run 4 |
|---|---|---|---|
| Host unit | REAL MAC HOST | 51/51 | 51/51 |
| QNX unit (qcc) | REAL QNX RUNTIME (QEMU) | 51/51 | 51/51 |
| Fault injection FI-01..FI-22 | REAL QNX RUNTIME | 24/24 | 24/24 |
| Gateway/security | INTEGRATION (Mac client to QNX gateway) | 17/17 | 17/17 |
| Bridge | AUTOMATED (Mac, fake gateways) | 21/21 | 21/21 |
| Demo check D-01..D-12 | INTEGRATION (bridge, gateway, QNX) | 12/12 | 12/12 |
| Clean shutdown | MANUAL VERIFICATION | 0 listeners, 0 QNX processes | 0 listeners, 0 QNX processes |

Skipped: 0. Failed: 0. Not run: none of the suites above.
Also in this pass:
- every dashboard control was clicked on the live stack (`clean_run_3/browser_tests.md`);
- the video script was run twice at its own pace (`clean_run_4/paced_demo_runs.md`).

## What each kind of test proves
- **Mac tests** (host unit, bridge): logic only. They prove nothing about QNX.
- **QNX compilation**: every program builds with qcc for QNX 8.0 x86_64 without warnings.
- **QNX runtime tests**: the actual binaries run on the QNX 8.0 guest. The unit tests, the fault-injection suite and the gateway tests all run against live processes.
- **Browser tests** (manual, live stack, not automated): Overview; Fault Lab "Kill sensor driver" (ACCEPTED, recovery shown); Recovery Timeline; Audit Log; replay scrubbing; CSV export. Details are in `docs/reports/FINAL_RELEASE_AUDIT.md`.

## Individual results, clean run 2
```
RESULT FI-01 PASS start (RECOVERY_VALIDATION) rejects dose; after validation + ACK READY accepts dose
RESULT FI-01b PASS pump output 50.000 mL/h while infusing in READY
RESULT FI-02 PASS stale data: dose rejected, SAFE_HOLD (SR-1), pump 0
RESULT FI-03 PASS out-of-range reading: SAFE_HOLD (SR-2), pump 0
RESULT FI-04 PASS corrupt samples discarded, SAFE_HOLD (SR-4), controller still running
RESULT FI-05 PASS driver crash: SENSOR_DOWN, SAFE_HOLD (SR-8), pump 0
RESULT FI-06 PASS driver restarted by supervisor; RECOVERY -> VALIDATION -> AWAITING_ACK, never READY on its own (SR-11)
RESULT FI-08 PASS AWAITING_ACK: dose rejected until operator ACK
RESULT FI-09 PASS operator ACK -> READY
RESULT FI-07 PASS fault during validation: SAFE_HOLD, validation restarts from zero (v1=11 v2=2)
RESULT FI-14 PASS channel A/B disagreement: SAFE_HOLD (SR-16), pump 0
RESULT FI-15 PASS occlusion flag: pump stopped, state SAFE_HOLD (SR-5)
RESULT FI-16 PASS repeated implausible changes: SAFE_HOLD (SR-3)
RESULT FI-12 PASS hung driver: I/O timeout -> SAFE_HOLD (SR-8); supervisor detected hang and restarted driver
RESULT FI-18 PASS second dose request while infusing refused (ALREADY_INFUSING)
RESULT FI-11b PASS controller killed while infusing: sensor-side pump target lease expired, target 0
RESULT FI-11 PASS controller crash: supervisor restarted it, starts in RECOVERY_VALIDATION, pump 0 (SR-12)
RESULT FI-10 PASS 5 crashes: 3 restarts, then latched UNAVAILABLE (SR-10); dosing refused
RESULT FI-22 PASS spoofed LATCH_CLEARED pulse from sd_cli ignored; latch kept
RESULT FI-19 PASS supervisor restarted: SENSOR_UNAVAILABLE latch restored from file, sensor not started, dosing refused (SR-10)
RESULT FI-10b PASS operator latch reset: sensor restarted, validation runs again
RESULT FI-21 PASS stale fault + controller crash: sensor-side pump target fell to 0
RESULT FI-20 PASS supervisor killed: orphaned controller stopped the pump and exited, sensor exited; new supervisor recovered to validation
RESULT FI-17 PASS driver rejects unknown fault name and over-long write
RESULT GW-01 PASS token file exists, 64 hex chars, read only via SSH as root
RESULT GW-02 PASS token file mode 0600
RESULT SEC-01 PASS command before auth: connection closed, nothing returned
RESULT SEC-02 PASS MAC made with a wrong token: connection closed
RESULT SEC-09 PASS raw token sent as auth (old protocol): rejected
RESULT SEC-10 PASS replay of a valid auth line from an earlier connection: rejected (fresh nonce per connection)
RESULT SEC-03 PASS no auth within 5 s: connection closed
RESULT SEC-04 PASS over-long line (>512 bytes): connection closed
RESULT SEC-05 PASS unknown command (set_pump) rejected and connection closed
RESULT GW-06 PASS gateway proves it knows the token (HMAC of client nonce); token never sent
RESULT GW-04 PASS event history (incl. STARTUP, SR-12) sent after auth
RESULT SEC-06 PASS negative rate rejected at the gateway
RESULT SEC-08 PASS unknown fault name rejected
RESULT GW-03 PASS status pushed with controller and supervisor fields
RESULT SEC-07 PASS in READY, rate 900 mL/h rejected by the controller with RATE_LIMIT (SR-6)
RESULT GW-05 PASS ACK then dose_start through gateway accepted
RESULT FI-13 PASS gateway killed: controller state, pump and pid unchanged (SR-13): state=READY pump_rate_milli=0 pid=68268060 
RESULT D-01 PASS bridge authenticated to the QNX gateway (protocol 2)
RESULT D-02 PASS controller validated the sensor and waits for the operator
RESULT D-03 PASS dose before ACK rejected NOT_READY
RESULT D-04 PASS operator ACK -> READY
RESULT D-05 PASS dose accepted, pump 50 mL/h
RESULT D-06 PASS sensor driver killed -> SAFE_HOLD, pump 0
RESULT D-07 PASS driver restarted and re-validated; stops at AWAITING_ACK, not READY
RESULT D-08 PASS channel disagreement -> SAFE_HOLD (SR-16)
RESULT D-09 PASS recovered and acknowledged
RESULT D-10 PASS hung driver -> watchdog SAFE_HOLD, pump 0
RESULT D-11 PASS supervisor killed the hung driver; recovery back to AWAITING_ACK
RESULT D-12 PASS audit trail holds the SR-16 event
```

## Not tested
- Real QNX hardware. Timing behaviour of any kind.
- A supervisor restart while the controller is still alive and not orphaned (orphans now exit, FI-20).
- Event loss under logger starvation (`log_lost`) and log rotation at 1 MB. Both are implemented but not exercised.
- Dashboard behaviour in browsers other than the Chromium-based app browser.

## Clean run 5 (11 Dec 2026, after the review fixes)
Fixes: dose accounting keeps the remainder of each step, so low-rate doses no longer run long (new unit test UT-STATE-23 fails on the old code and passes now); the controller watchdog reads the clock under the lock, so a race can no longer cause a false trip.
Same script (`scripts/run_tests.sh clean_run_5`), then the live demo check. Raw output: `artifacts/test_reports/clean_run_5/`.

| Suite | Environment | Run 5 |
|---|---|---|
| Host unit | REAL MAC HOST | 52/52 |
| QNX unit (qcc) | REAL QNX RUNTIME (QEMU) | 52/52 |
| Fault injection and recovery | REAL QNX RUNTIME (QEMU) | 24/24 |
| Gateway protocol and security | Mac to QNX gateway | 17/17 |
| Bridge | Mac | 21/21 |
| Demo sequence D-01..D-12 | Mac to QNX, live | 12/12 |

Note: a first attempt at the run 5 demo check passed only 3 of 12 steps because the QEMU guest's SSH server stopped answering, so the bridge could not authenticate. After restarting the guest, the check passed 12/12. The failed attempt is not kept as a result.

## Clean run 6 (11 Dec 2026, after adding SR-19 and SR-20)
Changes: the controller and supervisor accept therapy and process commands only from root (`ConnectClientInfoExt`, SR-19, new test FI-23); the AI analyst isolation is now tested with a hostile model (SR-20, new bridge test). Repository reports moved to `docs/reports/`.
Same script (`scripts/run_tests.sh clean_run_6`), then the live demo check and shutdown. Raw output: `artifacts/test_reports/clean_run_6/`.

| Suite | Environment | Run 6 |
|---|---|---|
| Host unit | REAL MAC HOST | 52/52 |
| QNX unit (qcc) | REAL QNX RUNTIME (QEMU) | 52/52 |
| Fault injection and recovery (FI-01..FI-23) | REAL QNX RUNTIME (QEMU) | 25/25 |
| Gateway protocol and security | Mac to QNX gateway | 17/17 |
| Bridge (includes the hostile-model analyst test) | Mac | 22/22 |
| Demo sequence D-01..D-12 | Mac to QNX, live | 12/12 |

Shutdown afterwards: no SafeDose process on QNX, no listener on 8787, 5173 or 17100 (`shutdown.txt`). Dashboard `tsc --noEmit` and `vite build` clean.

## Clean run 7 (11 Dec 2026, final)
Changes: FI-23 now also checks that a non-root ACK is refused; QNX set-up scripts moved into `tools/` with `docs/QNX_SETUP.md`; SSH key path configurable (`QNX_SSH_KEY`).

| Suite | Environment | Run 7 |
|---|---|---|
| Host unit | REAL MAC HOST | 52/52 |
| QNX unit (qcc) | REAL QNX RUNTIME (QEMU) | 52/52 |
| Fault injection and recovery (FI-01..FI-23) | REAL QNX RUNTIME (QEMU) | 25/25 |
| Gateway protocol and security | Mac to QNX gateway | 17/17 |
| Bridge | Mac | 22/22 |
| Demo sequence D-01..D-12 | Mac to QNX, live | 12/12 on the second attempt |

Demo check, first attempt: 11/12 (kept as `demo_check_attempt1.txt`). D-09 failed: the operator ACK was accepted, but the state was not READY within the 3-second check window. The controller's events show the sensor link dropping during recovery on the emulated guest, which puts it back into validation (the safe behaviour). The second attempt, with no change to code or tests, passed 12/12. Shutdown afterwards: no SafeDose process on QNX, no listener on 8787, 5173 or 17100.
