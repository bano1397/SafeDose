> Planning document written before implementation (7 Dec 2026). Some paths and names changed during the build; the README and `docs/` describe the final system.

# Implementation roadmap

> Planning document written before implementation. Some names and paths changed during the build; the docs in `docs/` describe the final code.

Today is Mon 7 Dec 2026. We submit on Mon 14 Dec. Tue 15 Dec is a buffer; the hard deadline is 14:00 ET, which is 00:00 PKT on 16 Dec. This is a solo build, and Codegeist (due 23 Dec) runs in parallel.

| Day | Date | Goals | Exit check (evidence) | Cut line if late |
|---|---|---|---|---|
| 0 | Mon 7 | Phase 0 research and architecture, then **approval** | Docs exist, probe proven | — |
| 1 | Tue 8 | 1. POC: hostfwd 7100, devctl round trip, timer-pulse loop 2. `common/` protocol, CRC, validate, state modules 3. Host unit tests 4. `flowsensor` resource manager with read, devctl and fault writes | UT pass on host and on QNX. `cat /dev/flow0` works. RM-01..07 | multi-client (RM-08) |
| 2 | Wed 9 | `safedose_ctl`: control loop, name channel, event log, pump simulation. `sd_cli` test client | FI-01..04 pass on QNX | slog2 |
| 3 | Thu 10 | `safedose_sup`: spawn, waitpid, health PING, pulses, restart policy, latch. Controller restart | FI-05..12 pass on QNX | controller self-restart (FI-11) → document as a limitation |
| 4 | Fri 11 | `safedose_gw` with token, bridge (SSE), dashboard skeleton connected live: state, sensor, alerts | Dashboard shows real QNX state and OFFLINE works | — |
| 5 | Sat 12 | Dashboard: fault controls, decision log, incident timeline and replay, recovery panel, test results panel. `run_tests.sh` writes reports | DB-01..06. Full regression green | scenario runner, AI summary |
| 6 | Sun 13 | **Feature freeze.** README, docs, qnx_technology_mapping, clean-build test, security review, screenshots. Record the video | CB-01 passes. Video at 2:45 or less | codelab |
| 7 | Mon 14 | Devpost text, JUDGING_EVIDENCE, checklist. **Shehar Bano approves the GitHub publish**, uploads to YouTube, then **submits** | Submission page complete | — |
| 8 | Tue 15 | Buffer: fix anything found, and the codelab PR if there is time | — | — |

## Order of work inside the build (from the master prompt)
1. Protocol
2. Resource manager
3. Test client
4. State machine
5. Controller
6. Supervisor
7. Recovery
8. Bridge
9. Dashboard
10. Timeline
11. Fault-injection integration

## Development log
`SafeDose/DEVLOG.md` gets one entry per working session, recording what was built, tested and found.
