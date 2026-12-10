> Snapshot from 7 Dec 2026. Later changes and the latest results (clean run 6) are in `docs/reports/FINAL_TEST_RESULTS.md`.

# SafeDose final pre-submission audit (7 Dec 2026)

Project: SafeDose by Shehar Bano. QNX Global Hackathon 2026, category Robotics & Medical.
Target: QNX 8.0 (SDP 8.0, `qcc -Vgcc_ntox86_64`) in a QEMU x86_64 guest on an Apple Silicon Mac. No hardware.
Code under test: commit `2aebd59`, which is the same commit as `origin/main`. Only docs changed after it (listed below).

## Verdict: READY FOR VIDEO RECORDING, then READY FOR SUBMISSION AFTER VIDEO UPLOAD, with disclosed limitations

| Area | Status | Evidence |
|---|---|---|
| Source code | VERIFIED | builds with `-Wall -Wextra -Werror`; no TODO, skipped or `.only` tests |
| QNX implementation | VERIFIED | QNX runtime tests; `pidin` shows 4 processes; `/dev/flow0` mode 0600; slog2 and `events.log` on QNX record every decision |
| Safety controller | VERIFIED WITH LIMITATIONS | FI-01..FI-22 24/24 ×4; browser fault matrix; limitations 4–8 |
| Security | VERIFIED WITH LIMITATIONS | SEC/GW 17/17 ×4; no session key; local IPC not authenticated |
| Gateway | VERIFIED | protocol 2 HMAC; token only on QNX (mode 0600), never on the Mac disk |
| Integration | VERIFIED | demo check 12/12 ×4; browser drove the real QNX stack |
| Regression | VERIFIED | runs 3 and 4 identical: 0 fail, 0 skip |
| Dashboard | VERIFIED WITH LIMITATIONS | every control clicked (`clean_run_3/browser_tests.md`); Chrome-based pane only |
| Fault injection | VERIFIED | all 9 fault buttons plus the latch, from the browser, cross-checked in QNX `events.log` |
| Audit Log | VERIFIED | filters, CSV (0 formula cells), JSON; event ids restart after a controller restart (limitation 14) |
| Incident Replay | VERIFIED | 7 recordings; scrubbed the full range; state order matches events; slider clamps |
| AI analyst | VERIFIED WITH LIMITATIONS | cannot change state; accepts only event ids; its summary was partly wrong, so never use it as evidence |
| Demo | VERIFIED | paced runs at script timings: run 1 9/9 plus a harness miss confirmed by events, run 2 10/10 |
| Video timing | VERIFIED WITH LIMITATIONS | system steps fit 2:45; narration speed is yours to check when recording |
| GitHub | VERIFIED WITH LIMITATIONS | public, Apache-2.0 detected, HEAD = local commit; the doc fixes below are not pushed |
| Devpost | VERIFIED | text accurate; checklist in `submission/DEVPOST_CHECKLIST.md`; YouTube link does not exist yet |
| Competition compliance | VERIFIED WITH LIMITATIONS | rules re-read on qnx.devpost.com today; see the risks below |
| Secrets and licence | VERIFIED | no token, key, `.env`, SDK or licence serial in the tree |

## Feature testing matrix

| Feature | Expected | Test performed | Environment | Result | Evidence |
|---|---|---|---|---|---|
| QNX build | builds without warnings | clean build ×2 | REAL QNX TOOLCHAIN | PASS | `clean_run_3,4/qnx_build.txt` |
| Safety core logic | 51 cases | unit tests built with cc and with qcc | REAL MAC HOST + REAL QNX RUNTIME | 51/51 ×2 each | `unit_*_run.txt` |
| 22 fault and recovery scenarios | safe state, bounded restarts, latch | `fi_tests.sh` on the guest | REAL QNX RUNTIME | 24/24 ×2 | `fi_qnx_run.txt` |
| Gateway auth and allow-list | rejects bad auth, replays, long lines, unknown commands | `gw_test.py` | INTEGRATION | 17/17 ×2 | `gw_security_run.txt` |
| Bridge relay and impostor rejection | relays only a proven gateway | `node --test` | AUTOMATED (mocked gateway) | 21/21 ×2 | `bridge_run.txt` |
| Full demo path | D-01..D-12 | `demo_check.sh` | INTEGRATION | 12/12 ×2 | `demo_check.txt` |
| Stale, Range, Spike, Corrupt, Occlusion, Disagreement buttons | SAFE_HOLD with SR-1/2/3/4/5/16, pump 0; Clear gives AWAITING_ACK | browser clicks | REAL BROWSER + QNX | PASS ×6 | `browser_tests.md` |
| Kill sensor / Kill controller / Hung driver | pump 0; restart; never READY without ACK | browser clicks | REAL BROWSER + QNX | PASS ×3 | same |
| Restart latch and reset | latch at the 3rd kill in 60 s; Reset clears | browser clicks | REAL BROWSER + QNX | PASS | same |
| Start / Stop / ACK | NOT_READY before ACK; ALREADY_INFUSING; stop sets pump 0 | browser clicks | REAL BROWSER + QNX | PASS | same |
| Invalid dose input | refused | form disables Start; QNX rejects in SEC-07/SEC-06 | BROWSER + INTEGRATION | PASS | same, `gw_security_run.txt` |
| Overview, Live Monitoring, Recovery Timeline | live values | opened and read | REAL BROWSER | PASS | same |
| Audit filters, CSV, JSON | correct rows; safe CSV | clicked; blobs inspected | REAL BROWSER | PASS | same |
| Replay scrubbing | state follows the recording | full-range scrub | REAL BROWSER | PASS | same |
| Analyst | advisory only | Summarise and API; injection attempt | REAL BROWSER + local model | PASS (cannot act); summary inaccurate | same |
| `run_demo.sh`, `stop_demo.sh --qnx` | start everything; leave nothing running | run ×4 | MANUAL VERIFICATION | PASS | `shutdown.txt` |
| Video script timings | each step done before its next cue | paced runs ×2 | REAL BROWSER + QNX | PASS | `clean_run_4/paced_demo_runs.md` |
| Other browsers, real hardware, timing, log rotation under load | - | - | NOT TESTED | - | not available, or not allowed by the licence |

## Changes made in this audit (all local, none pushed)
1. **Licence wording.** Docs and the Devpost text said how QNX's `getppid()` behaves. That reads as a functional evaluation of QNX software, which licence §4.6(i) forbids. It is reworded as our own bug. The hung-driver text now presents the timeout as a design mistake of ours, citing the QNX documentation.
2. **Demo script.** After a driver kill, SAFE_HOLD lasts under a second. The script now says so and points to the Recovery Timeline.
3. **Privacy.** Removed a local folder path that named a family member from `docs/reports/FINAL_RELEASE_AUDIT.md`. It is already public in commit `2aebd59` and is removed from the current files on your next push. It stays in git history unless the history is rewritten.
4. **Broken references.** Fixed 2 stale paths. Labelled the `docs/reports/plans/` folder as pre-implementation planning documents.
5. **Docs updated.** Updated the counts and evidence paths. Added `submission/DEVPOST_CHECKLIST.md` and this file.

No code changed, so no rebuild was needed. Runs 3 and 4 tested the exact code on GitHub.

## Items from the prompt that are not part of SafeDose
LiDAR beams, encoder, E-stop, port 7600, 64/64 tests, T1–T15, authorisation expiry, and "750 ms supervisor trust". Where SafeDose has an equivalent, it was tested: the restart latch, latch persistence (FI-19), gateway impostor checks (SEC-09/10 and the bridge tests), capture-time validation (UT-VAL-17), logging outside the control loop, local IPC (limitation 9) and spoofed pulses (FI-22).

## Potential disqualification and submission risks
1. **Video not yet made.** It must be public on YouTube (not Unlisted) and under 3:00. The script runs to about 2:55 with the cards, which is tight; cut narration rather than overrun.
2. **Doc fixes not pushed.** GitHub still has the older `getppid` wording and the family path. Push before submitting.
3. **Licence §4.6.** No timing figures anywhere. The Live Monitoring view shows control-cycle and overrun counts of SafeDose's own loop; avoid lingering on them on camera.
4. **Medical framing.** Every surface says "engineering simulation, not a medical device". Keep that on the end card.
5. **AI analyst.** Do not show its summary as authoritative; skip it in the video.
6. **Third-party IP.** No logos or music in the repo. Use no music, or music you own.
7. **Deadline.** 15 Dec 2026, 2:00 pm EST (16 Dec, 00:00 PKT), checked today. Submitting today is well ahead of it.
