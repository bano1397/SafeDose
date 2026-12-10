# Testing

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

Clean run 5 (11 Dec, after the review fixes): unit 52/52 on the Mac and on QNX (new UT-STATE-23), fault injection 24/24, gateway 17/17, bridge 21/21, demo 12/12. See `docs/reports/FINAL_TEST_RESULTS.md`.
Clean run 6 (11 Dec, after SR-19 and SR-20): unit 52/52 on the Mac and on QNX, fault injection 25/25 (new FI-23), gateway 17/17, bridge 22/22 (new analyst isolation test), demo 12/12.

Clean runs 3 and 4 (7 Dec): same results as runs 1 and 2.

Raw output: `artifacts/test_reports/clean_run_1/` to `clean_run_6/` (`run.log`, each suite's report, `demo_check.txt`, `shutdown.txt`).
No timing figures are recorded or claimed (QNX licence).

## Suites
- `tests/unit/test_main.c`: CRC, validation (including UT-VAL-17, timestamp going backwards), the state machine (including a 200,000-input random property test), restart policy, events, and SHA-256/HMAC against FIPS 180-4 and RFC 4231 vectors.
- `tests/qnx/fi_tests.sh`: fault injection and recovery on QNX. It asserts on state, reason and SR rule only.
- `tests/gw/gw_test.py`: gateway protocol 2 and its security behaviour.
- `bridge/test/`: bridge validation, cross-site request protection, path traversal, and fake, impostor and silent gateways.
- `scripts/demo_check.sh`: the video's demo sequence through the real stack.

## Failures found and fixed (failing runs are kept)
1. The supervisor killed every restarted sensor because of an unsigned time underflow (FI-06). Run kept: `artifacts/test_reports/fi_qnx_run1_before_fixes.txt`.
2. A hung driver was never detected (`hangs=0->0`): our design relied on `TimerTimeout`, which by design waits for the driver's reply to the unblock pulse, and a hung driver never replies (FI-12). Fixed with a watchdog thread and a separate PING thread. Run kept: `fi_qnx_run3_before_sup_fix.txt`.
3. The orphan check based on `getppid()` never fired in our test (FI-20, final audit). Fixed with a parent liveness probe.
4. The two review rounds are listed in `SECURITY_REVIEW.md`, each with its test.
5. Weak tests were tightened (FI-07, FI-10, FI-11b; two gateway tests in the first round).

## Not tested
See `docs/reports/FINAL_TEST_RESULTS.md`.
