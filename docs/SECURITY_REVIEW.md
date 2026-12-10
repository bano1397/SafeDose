# Security and safety review

An independent, adversarial review of all QNX C code was done during development, by a reviewer agent that had read-only access. Its findings and what was done about each are below. "Fixed" means the code was changed and the regression run in `TESTING.md` passed after the change.

| # | Severity | Finding | Status |
|---|---|---|---|
| 1 | High | The simulated pump target lived in the sensor and only changed on `SET_TARGET`, so if the controller died or stalled the line kept flowing. | **Fixed.** The target is now a lease: the controller refreshes it every cycle, and the sensor drops it to 0 if no refresh arrives for 300 ms. Test FI-11b. |
| 2 | High | A second DOSE_START during an infusion reset the delivered volume, so repeated requests could bypass the VTBI limit. | **Fixed.** New reason `ALREADY_INFUSING`. Test FI-18. |
| 3 | Medium | Local QNX IPC has no authentication: any local process could send controller pulses (for example a fake LATCH_CLEARED), or open `/dev/flow0`. | **Partly fixed.** The controller accepts safety pulses only from its parent supervisor (`ConnectClientInfoExt`). `/dev/flow0` is now mode 0600. **Since 11 Dec (SR-19, FI-23):** DOSE_START and OP_ACK to the controller, and KILL and RESET_LATCH to the supervisor, are accepted only from root; any root process is still trusted (see `KNOWN_LIMITATIONS.md`). |
| 4 | Medium | `status_json` in the gateway could write past its buffer if a future change made the output longer than 2 KB. | **Fixed.** A clamping formatter is used. |
| 5 | Medium | The supervisor's hang check did not cover a driver that hangs during `open()`. | **Fixed.** The outstanding-call clock starts before `open()`, with an atomic flag. |
| 6 | Medium | Some gateway calls (`name_open`, `open`) can block its single-threaded loop; unauthenticated clients can hold all 4 slots for 5 s. | **Open, accepted.** The gateway is outside the safety path (SR-13, FI-13), and it is reached only through an SSH tunnel. |
| 7 | Medium | The controller writes the audit file while holding its mutex, so a slow filesystem could delay the control and watchdog threads. | **Open, documented.** A logger thread would fix it. |
| 8 | Low | The gateway accepted `NaN` / `inf` numbers. | **Fixed** (`isfinite`). |
| 9 | Low | Event ids restart at 1 after a controller restart; malformed IPC messages are not logged as events. | **Open, documented.** |
| 10 | Low | Requests held by the simulated hang are never answered after `clear`. | **Accepted.** That is the point of the simulation; the supervisor kills the hung driver. |
| 11 | Low | `sd_cli fault` could over-read its buffer with a very long name. | **Fixed.** |
| 12 | Low | The supervisor's start-up check of `/dev/flow0` could be fooled by another process registering the path. | **Open, documented.** |

## Final release audit (2026-12-07): second round of independent reviews
Two independent reviewers, both with read-only access: one covering QNX and safety, one covering security, integration and the frontend. Both were asked to find failures, not to approve.

| # | Severity | Finding | Status |
|---|---|---|---|
| A1 | High | The pump-target lease was skipped while the sensor was in the stale fault, so a controller crash during a stale fault left the target non-zero. | **Fixed.** The lease check runs first in every mode. Test FI-21. |
| A2 | High | If only the supervisor crashed, the controller kept infusing, unsupervised, and ignored any new supervisor. | **Fixed.** The controller stops the pump, latches and exits; the sensor exits; a new supervisor starts cleanly. Test FI-20. The first fix's check (watching `getppid()`) never fired in our test; FI-20 caught that, and the final fix probes the parent with `kill(ppid,0)`. |
| A3 | High | CSV formula injection in the Audit export. | **Fixed.** Cells starting with `= + - @`, tab or CR get a `'` prefix. Checked in the browser (0 formula cells in a 54-row export). |
| A4 | High | The gateway gave no proof of identity, so any program listening on the tunnel port received the token. | **Fixed.** Protocol 2 mutual HMAC (tests SEC-09, SEC-10, GW-06, bridge "impostor gateway"). The remaining relay limit is documented (KNOWN_LIMITATIONS item 10). |
| A5 | Medium | `free()` was used on `ConnectClientInfoExt` memory. | **Fixed.** `ClientInfoExtFree()`. |
| A6 | Medium | Race between the final log flush and the logger thread at shutdown. | **Fixed.** `pthread_join` first. |
| A7 | Medium | The latch file was written without an error check or `fsync`. | **Fixed.** Checked, `fsync`ed and logged; status reporting is still open (KNOWN_LIMITATIONS item 6). |
| A8 | Medium | Gateway slot exhaustion by unauthenticated clients. | **Reduced.** The oldest unauthenticated client is evicted. Gateway bound to 127.0.0.1. |
| A9 | Medium | The bridge had no handshake timeout. | **Fixed.** 5 s timeout. Bridge test "silent peer". |
| A10 | Medium | Supervisor and controller messages are not authenticated, and the earlier "root only" wording was wrong. | **Open, documented** (KNOWN_LIMITATIONS item 9). |
| A11 | Low | A capture timestamp going backwards was accepted. | **Fixed.** Now CORRUPT (UT-VAL-17). |
| A12 | Low | Log rotation overwrote the previous file. | **Fixed.** Three generations are kept. |
| A13 | Low | Replay selection race; slider `max=-1` on an empty recording. | **Fixed.** |
| A14 | Low | The analyst could run several 180 s requests at once. | **Fixed.** One at a time (HTTP 429). |
| A15 | Low | Weak tests: FI-07 could pass vacuously; FI-10 accepted 0 restarts; FI-11b did not check that the target was non-zero first. | **Fixed.** Assertions tightened. |
| A16 | Low | Event ids repeat after a controller restart; delivered volume is capped at 1 s per cycle; WARNING returns to READY without an ACK. | **Open, documented.** |

Disagreement recorded: the safety reviewer rated item A10 more severely than the first review (where it was row 3, "partly fixed"). The final wording follows the safety reviewer.

## Tested security behaviour (gateway, `tests/gw/gw_test.py`, 17 checks)
- SEC-01: command before auth.
- SEC-02: MAC made with a wrong token.
- SEC-03: no auth within 5 s.
- SEC-04: over-long line.
- SEC-05: unknown command.
- SEC-06: negative rate.
- SEC-07: rate above the SR-6 limit.
- SEC-08: unknown fault name.
- SEC-09: raw token sent as auth (old protocol).
- SEC-10: replay of an earlier auth line.
- GW-02: token file is mode 0600.
- GW-06: the gateway proves it knows the token.
- FI-13: gateway killed with no change on the safety side.

## Bridge (Mac)
Listens on 127.0.0.1 only, command allow-list with range checks, same-origin check against cross-site requests, body size limit, no path traversal in recording names, and the token never reaches the browser. See `bridge/README.md` and the bridge tests.
