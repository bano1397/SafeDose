# SafeDose handover report (Shehar Bano, QNX Global Hackathon)

## A. Completion status
| Item | Status |
|---|---|
| QNX programs (flowsensor, safedose_ctl, safedose_sup, safedose_gw, sd_cli) | DONE, run on QNX 8.0 (QEMU) |
| Unit, fault-injection, security and bridge tests | DONE, all passing (section E) |
| Bridge and dashboard (7 views + advisory analyst) | DONE; checked in Chrome on the live stack (section E) |
| Docs, LICENSE, .gitignore, demo script, Devpost text | DONE (drafts for your review) |
| Git commit, GitHub repo, push | DONE: commit 2aebd59 pushed to the public repo github.com/bano1397/SafeDose. The doc corrections from the pre-submission audit are local, NOT pushed yet. |
| Demo video, YouTube | NOT DONE: you record it |
| Devpost submission | NOT DONE: you submit and tick the boxes |

## B. Features
- Sensor resource manager at `/dev/flow0` with 7 fault modes (stale, range, spike, corrupt, occlusion flag, channel disagreement, hang) plus none. You can use it from the shell with `cat` and `echo`.
- The controller validates every sample against SR-1 to SR-5 and SR-16. The pump runs only in READY.
- Recovery after any failure follows a fixed path: SAFE_HOLD, 50 valid samples, operator ACK, then READY. Restart alone never restores READY.
- The watchdog thread (SR-17) stops the pump if a driver hangs.
- The supervisor detects crashes and hangs. It restarts a process at most 3 times in 60 s, with backoff, and then latches until an operator reset.
- The pump target works as a lease: if the controller dies, the target falls to 0.
- The audit log is a JSON line file and slog2, and every entry names its SR rule.
- The gateway uses an HMAC-SHA256 challenge-response (protocol 2, mutual proof, token never sent), binds 127.0.0.1 only, uses a command allow-list, enforces line limits and is not part of the safety path.
- Dashboard views: Overview, Live Monitoring, Safety Controls, Fault Lab, Recovery Timeline, Incident Replay, Audit Log, plus a local Ollama analyst that is advisory only.

## C. Architecture
See `docs/ARCHITECTURE.md`. In short, the processes are isolated and talk through QNX message passing, pulses and devctl. The safety core is pure C and tested on both the Mac and QNX.

## D. QNX proof
See `docs/QNX_IMPLEMENTATION.md`. The evidence:
- QNX unit test run with `uname`: `QNX qnxdemo 8.0.0 ... x86_64`, in `artifacts/test_reports/clean_run_2/unit_qnx_run.txt`.
- Second bug found by testing: our first orphan check (watching `getppid()`) never fired in FI-20; replaced by a direct parent liveness probe, `kill(ppid, 0)`.
- Design mistake found by testing: relying on `TimerTimeout` alone for a hung resource manager: found by FI-12, fixed with SR-17. The failing runs are kept.

## E. Test table
| Suite | Result |
|---|---|
| Host unit (as of 7 Dec; latest clean run 6: 52/52, fault injection 25/25, bridge 22/22, see FINAL_TEST_RESULTS.md) | 51/51 |
| QNX unit (qcc) | 51/51 |
| QNX fault injection | 24/24 |
| Gateway/security | 17/17 |
| Bridge | 21/21 |
| Demo sequence check (D-01..D-12, live QNX) | 12/12 |
| Dashboard in browser (Chrome, live stack) | Overview, Fault Lab kill, Recovery Timeline, Audit Log, Replay scrubbing and CSV export (0 formula cells) checked. Other browsers NOT TESTED. |

Each line was run four times from a clean build with identical results: `artifacts/test_reports/clean_run_1/` to `clean_run_4/` (`docs/reports/FINAL_TEST_RESULTS.md`). The pre-submission audit is in `docs/reports/FINAL_PRE_SUBMISSION_AUDIT.md`.

Details are in `docs/TESTING.md`.

## F. Agent review report
- **Backend/frontend agent:** built the bridge and dashboard and verified them live with curl and the browser. It reported that the AI analyst once got the event order wrong. That is acceptable because the analyst is advisory only, and the limitation is documented.
- **Adversarial QNX/safety/security agent (round 1):** found 12 items. Both high-severity items and 5 medium/low items are fixed; the rest are documented in `docs/SECURITY_REVIEW.md`.
- **Release audit (round 2, two independent AI reviewers):** found, among others, the plaintext token, no target lease while the sensor was frozen, the orphaned-controller case, unbounded logging under the mutex, CSV formula injection and three weak tests. All fixed and covered by new tests (FI-18..FI-22, SEC-09/10, GW-06, UT-SHA, UT-VAL-17), or documented (audit table A1–A16 in `docs/SECURITY_REVIEW.md`). Every fix was re-checked by running it, not by reading the agent's claim.

## G. Exact run commands
```bash
cd SafeDose
```
```bash
scripts/build.sh
```
```bash
scripts/run_tests.sh
```
```bash
scripts/run_demo.sh
```
The QEMU VM must be running first, from `../vm/run-qnx-x86_64.sh`.

## H. Demo script
`demo/DEMO_SCRIPT.md`: under 3 minutes, all live. Do not show the token, keys, licence or any timing.

## I. GitHub and Devpost readiness
- Not ready to publish until you approve. Repo: `bano1397/SafeDose`. Commits must have you as the only author.
- `.gitignore` excludes the build, node_modules, the token, keys and recordings.
- The Devpost text is a draft in `submission/DEVPOST_TEXT.md`.

## J. Limitations
See `docs/KNOWN_LIMITATIONS.md`. In short:
- Not a medical device, and QEMU only.
- If the supervisor dies, the controller and sensor stop safely (SR-18), but nothing restarts them.
- Local IPC between processes on the guest is not authenticated (sender pid is checked for pulses only).
- The gateway HMAC has no session key, so a relay attacker on the path is not stopped; the tunnel is SSH.
- Fault injection is enabled in the shipped build.
- Not tested: real hardware, timing, log rotation under load, other browsers.

## K. File locations
- `qnx/`: the QNX programs.
- `tests/`: the test suites.
- `bridge/`, `dashboard/`: the Mac side.
- `scripts/`: build, test, run and SSH helper scripts.
- `docs/`: all documentation.
- `artifacts/test_reports/`, `evidence/`: test reports and evidence.
- `demo/`, `submission/`: demo script and Devpost text.

## L. Your next steps
1. Read the docs and the Devpost text.
2. Say yes to the git commit and the GitHub push.
3. Record the video.
4. Submit on Devpost by 14 Dec.

## M. Verdict
READY WITH DISCLOSED LIMITATIONS (see `docs/reports/FINAL_RELEASE_AUDIT.md`). The project is functionally complete and tested twice from clean on QNX 8.0 in QEMU. The remaining work is outward-facing: publishing, the video and the submission, and you control all three.
