> Snapshot from 7 Dec 2026. Later changes and the latest results (clean run 6) are in `docs/reports/FINAL_TEST_RESULTS.md`.

# SafeDose final release audit (2026-12-07)

Project: SafeDose by Shehar Bano, QNX Global Hackathon, Robotics & Medical.
Audited: `QNX_Hackathon/SafeDose`, on QNX 8.0 (SDP 8.0, `qcc`) in a QEMU x86_64 guest. No hardware.

## Overall verdict: READY WITH DISCLOSED LIMITATIONS

Nothing was committed, pushed, uploaded, recorded or submitted.

## Verdict per area

| Area | Status | Evidence |
|---|---|---|
| QNX build (qcc, `-Wall -Wextra -Werror`) | VERIFIED | `clean_run_*/qnx_build.txt` |
| Safety core unit tests (host and QNX) | VERIFIED | 51/51 twice on each |
| Fault injection on QNX | VERIFIED | 24/24 twice |
| Gateway security | VERIFIED WITH LIMITATIONS | 17/17 twice; no session key (relay limit) |
| Bridge | VERIFIED | 21/21 twice |
| Live demo sequence | VERIFIED | `demo_check.sh` 12/12 twice |
| Clean shutdown | VERIFIED | `shutdown.txt`: 0 listeners on the Mac, 0 SafeDose processes on QNX |
| Dashboard in Chrome | VERIFIED WITH LIMITATIONS | Overview, Fault Lab, Timeline, Audit Log, Replay scrubbing, CSV export; other browsers not tested |
| AI analyst | VERIFIED WITH LIMITATIONS | advisory only: no command access, state and dose count unchanged by a call; its prose can order events loosely |
| Supervisor loss | VERIFIED WITH LIMITATIONS | FI-20: safe stop; no automatic restart of the supervisor |
| Log rotation and `log_lost` counter | NOT TESTED | code reviewed only |
| Timing / real-time behaviour | NOT TESTED | not allowed to publish (QNX licence §4.6), and QEMU is not representative |
| Real hardware | NOT TESTED | none used |
| Docs and Devpost text | VERIFIED | counts match the logs; AI review disclosed |
| Secrets scan | VERIFIED | no licence serial, private key or API key in the tree; `.gitignore` covers token, keys, `.env`, build |

## Audit items that do not apply to SafeDose

The audit prompt was written for a robot project. Mapped items:

| Prompt item | SafeDose |
|---|---|
| LiDAR, encoder | not applicable; the sensor is the simulated flow resource manager `/dev/flow0` |
| E-stop latch | mapped to the restart latch and its persistence (FI-10, FI-10b, FI-19) |
| Port 7600 gateway spoofing | mapped to gateway 7100 and the bridge's server proof (SEC-09, SEC-10, bridge impostor tests) |
| 64/64 tests, T1–T15 | not applicable; the real totals are above |

## Issues found and fixed in this audit
1. Token sent in plain text: replaced by HMAC-SHA256 challenge-response with mutual proof.
2. Pump target not leased while the sensor was frozen: lease check moved first (FI-21).
3. Orphaned controller kept infusing (our first orphan check never fired): `kill(ppid,0)` probe (FI-20).
4. Fake pulses from other processes: sender checked (FI-22).
5. Logging under the safety mutex: moved to a logger thread, with rotation.
6. Latch lost on supervisor restart: persisted with `fsync` (FI-19).
7. Backwards capture time accepted: now CORRUPT (UT-VAL-17).
8. Double start while infusing: `ALREADY_INFUSING`.
9. CSV formula injection: neutralised.
10. Replay race and slider overflow: fixed.
11. Analyst flooding: one request at a time (429).
12. Weak tests FI-07, FI-10, FI-11b: tightened.

Historical failing runs are kept: `artifacts/test_reports/fi_qnx_run1_before_fixes.txt`, `fi_qnx_run3_before_sup_fix.txt`.

## Process note
One hand-written evidence note, `evidence/01_flowsensor_first_run.txt`, was deleted by mistake during cleanup and has been recreated with a disclosure inside it. No test report was lost.

## Remaining limitations
See `docs/KNOWN_LIMITATIONS.md` (16 items, each with a status).
