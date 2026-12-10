# Known limitations

Each item was checked against the code during the final release audit on 2026-12-07 (items 9 and 16 updated on 11 Dec). Status: **Open** (still present), **Reduced** (partly fixed), or **Fixed** (kept here for the record, with the test that proves it).

## Scope
1. **Not a medical device.** No clinical validation, no IEC 62304 process, no ISO 14971 hazard analysis, no certification. The thresholds are simulation parameters, not clinical values. Passing these tests says nothing about medical-device safety.
2. **Simulated hardware.** The flow sensor and the pump are software. Channel B is derived from the same simulated line flow as channel A, so it shows the disagreement logic, not real sensor independence. The "pump" is the sensor-side target value; there is no physical actuator.
3. **QEMU only.** Everything ran in QEMU x86_64 (software emulation) on an Apple Silicon Mac, never on real QNX hardware. No timing or performance claims are made. The QNX licence terms also forbid publishing QNX performance figures.

## Safety
4. **Supervisor is still a single point of supervision. Status: Reduced.** If `safedose_sup` dies, the controller and sensor notice that their parent has gone. The controller stops the pump, latches and exits; the sensor exits (test FI-20). Nothing restarts the supervisor itself: an operator must start it again. A real system would use a hardware watchdog or the QNX High Availability Manager.
   *Found during the audit:* the first version of this check, which watched `getppid()`, never fired in FI-20. The final code probes the original parent with `kill(ppid, 0)`.
5. **Freshness trusts the sensor's own capture clock.** Each sample carries the sensor's `CLOCK_MONOTONIC` capture time (`t_ms`).
   - A sensor that freezes its clock while the sequence number keeps advancing is caught as stale after 300 ms.
   - A capture time that goes backwards is rejected as CORRUPT (UT-VAL-17).
   - A sensor that reports a fresh-looking time for old data cannot be detected. That would need an independent time source.
6. **Latch persistence depends on one file. Status: Reduced.** The SENSOR_UNAVAILABLE latch is written to `/data/safedose/sensor_latched` (with `fsync`) and restored when the supervisor starts (FI-19).
   - If that file is deleted, the latch is lost. Even then the system starts in SAFE_HOLD and needs 50 valid samples plus an operator ACK.
   - A failed write is logged to slog2, but not shown in the status.
   - The controller's own restart limit is not persisted. After it is reached the controller stays down, and the pump-target lease keeps the pump at 0.
7. **WARNING can return to READY without an ACK.** After 10 clean samples WARNING goes back to READY. The infusion has already been stopped and does not resume on its own (SR-7). The operator ACK is required only on the path out of SAFE_HOLD.
8. **Delivered volume is limited to 1 s of flow per control cycle.** The cap guards against clock jumps. It can only be reached if READY lasted more than 1 s without a valid sample, and the stale rule ends READY before that.

## Security
9. **Local QNX processes are authorised by user id only. Status: Mostly closed (11 Dec).**
   - The controller accepts safety pulses only from its own parent supervisor (`ConnectClientInfoExt`, FI-22). `/dev/flow0` is mode 0600.
   - Since 11 Dec (SR-19, FI-23), DOSE_START and OP_ACK to the controller, and KILL and RESET_LATCH to the supervisor, are only accepted from root, checked with `ConnectClientInfoExt`. Other users get NOT_AUTHORIZED; DOSE_STOP and status stay open. Remaining gap: any root process is trusted, and there is no per-message signature between local processes. Remote commands arrive through the gateway, which runs as root, so for them the trust boundary is the gateway's HMAC handshake, not SR-19.
   - A further step would be per-message signatures, or QNX security policies that give each process only the abilities it needs; not implemented.
10. **Gateway link: no session key after the handshake. Status: Reduced.**
    - Protocol 2 uses a mutual HMAC-SHA256 challenge-response. Both ends prove they know the token, and the token never crosses the wire (SEC-09, SEC-10, GW-06). A fake gateway that does not know the token is refused, and nothing it sends is shown (bridge test "impostor gateway").
    - After the handshake, lines carry no per-message MAC. An active attacker on the path can relay the handshake and then inject commands. Confidentiality and integrity therefore rely on the SSH tunnel. The gateway now listens on 127.0.0.1 inside the guest, so the tunnel is the only way in.
    - There is one shared token per gateway start, and no user accounts or roles.
11. **Gateway availability.** The gateway is single-threaded with 4 client slots. When the slots are full, the oldest unauthenticated client is evicted. A client that stops reading can still stall the loop for up to 1 s per line (send timeout). The gateway is outside the safety path (FI-13).
12. **Fault injection ships enabled.** Root on the QNX guest can set faults on `/dev/flow0`, and the gateway forwards fault and kill commands. A real build would compile these out.

## Audit log
13. **Append-only by convention.** The file is opened with `O_APPEND`, but root can edit it. There is no hash chain or signature.
14. **Event ids restart at 1 when the controller restarts.** The log file keeps both runs in order. The dashboard and the analyst select by id, so a range can mix two controller runs.
15. **Logging is decoupled but can lose events under pressure.** File writes happen in a low-priority logger thread, outside the control mutex. If the logger falls more than 512 events behind, the oldest events leave the ring before they are written. They are counted in `log_lost`, but no alarm is raised.
    - Rotation keeps `events.log.1` to `.3` at 1 MB each; anything older is dropped.
16. **AI analyst is advisory and unreliable.** It runs only on a local Ollama model and has no path to commands (SR-20, tested with a hostile model whose output contains command JSON: no command reaches the gateway). It was verified live that calling it changed no state, events or dose count. In tests its prose sometimes misstated the order of events. Never use it as evidence. In the pre-submission test it also said the system was "ready to accept new dose requests" while it was in AWAITING_ACK. Do not use its text as evidence.
