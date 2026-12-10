# Safety requirements

These are for an engineering demonstrator only. They are not medical-device requirements.

## Core invariant
**SR-0.** A dosing request is accepted **only if** all of the following hold:
- the controller is in **READY**;
- the latest sensor sample is fresh, in range, plausible and intact;
- the request itself passes all limit checks.

In every other case the request is rejected with a stated reason. No AI or heuristic component can approve, authorise or override a dosing decision.

## Sensor trust
- **SR-1, freshness:** a sample older than `STALE_MS` (default 300 ms, 3 sensor periods) is stale. If stale samples last longer than `STALE_HOLD_MS` (default 1000 ms), the controller enters SAFE_HOLD.
- **SR-2, range:** flow outside 0.0 to 999.9 mL/h is impossible, and the controller enters SAFE_HOLD immediately.
- **SR-3, plausibility:** a change between consecutive samples larger than `MAX_DELTA` (default 50 mL/h per 100 ms) is implausible. One occurrence gives WARNING; 3 in a 2 s window give SAFE_HOLD.
- **SR-4, integrity:** a sample with a bad CRC-16, a wrong size or version, or a sequence number that does not increase is malformed. It is discarded and counted; 3 in a row give SAFE_HOLD.
- **SR-5, status flags:** a sensor-reported fault flag (simulated occlusion or air-in-line) gives SAFE_HOLD.
- **SR-16, redundant channel agreement (added during implementation):** each sample carries two independent flow channels (A and B). If they differ by more than `max(DISAGREE_ABS, DISAGREE_PCT of channel A)` (defaults 5 mL/h and 10 %), the sample is rejected and the controller enters SAFE_HOLD. A single channel that looks plausible is not trusted when its twin disagrees.

## Dosing request limits
- **SR-6:** rate must be within 0.1 to 500.0 mL/h.
- **SR-6:** volume to be infused (VTBI) must be within 0.1 to 1000 mL.
- **SR-6:** malformed or unknown message types get an `EINVAL` reply and an event entry.
- **SR-7 (revised during implementation):** while in WARNING, all new dosing requests are rejected **and the pump output is 0 mL/h**. When the controller returns to READY, a stopped infusion does **not** resume on its own; the operator must start it again.
  - *Why it changed:* the Phase 0 draft let an infusion continue through WARNING. During implementation this was judged unsafe for a demonstrator whose whole claim is "restart is not recovery": a plausibility warning means the flow measurement is in doubt, so the conservative choice is to stop. Automatic resumption was removed for the same reason.

## Failure handling
- **SR-8:** loss of the sensor service gives SAFE_HOLD on detection. Detection happens through:
  - a devctl error or kernel timeout on the sample request (checked every control period);
  - a supervisor notification pulse (driver crashed or exited);
  - **SR-17 (added during implementation), control-cycle watchdog:** a separate, higher-priority thread checks that control cycles keep completing. If no cycle has completed for `WATCHDOG_MS` (300 ms), it records a sensor I/O failure itself, which stops the pump. This exists because a hung resource manager can keep the control thread REPLY-blocked even after its `TimerTimeout` expires (the driver's channel uses `_NTO_CHF_UNBLOCK` and a hung driver never answers the unblock pulse). The supervisor's hang check (PING every 1 s, 500 ms limit, then SIGKILL) runs in its own thread for the same reason.
- **SR-9, entering SAFE_HOLD:**
  - the simulated pump output is commanded to 0 mL/h;
  - an alert is raised;
  - an event is recorded.
- **SR-10:** the supervisor restarts a failed sensor at most `MAX_RESTARTS` (default 3) times in `RESTART_WINDOW` (default 60 s), with backoff. If that limit is exceeded, it latches **SENSOR_UNAVAILABLE**, stays in SAFE_HOLD, and makes no further automatic restarts until the operator resets.
- **SR-11:** a restarted sensor never puts the controller into READY. The path is fixed:
  1. RECOVERY_PENDING
  2. RECOVERY_VALIDATION, which needs `VALIDATION_SAMPLES` (default 50) consecutive valid samples
  3. AWAITING_ACK
  4. READY, only after an operator acknowledgement
  - Any invalid sample during validation returns the controller to SAFE_HOLD.
- **SR-12:** when the controller process itself restarts, it starts in INITIALIZING and then goes to SAFE_HOLD. It never restores READY from earlier state.
- **SR-13:** if the dashboard or gateway link is lost, the safety behaviour does not change. The controller never depends on the dashboard.

## Auditability
- **SR-14:** every state transition, rejected request, fault detection, restart and acknowledgement is recorded. Each entry has:
  - a monotonic timestamp;
  - the cause;
  - the input values;
  - the rule ID that triggered it.
- **SR-18 (added in the release audit), loss of supervision:** if the supervisor process disappears, the controller stops the pump, latches SENSOR_UNAVAILABLE and exits, and the sensor exits, so a new supervisor starts from a clean SAFE_HOLD. The sensor-side pump target is a lease: it falls to 0 if the controller stops refreshing it for 300 ms, in every fault mode.
- **SR-19 (added 11 Dec), local authorisation:** only root processes (the gateway and `sd_cli`) may start a dose, acknowledge, kill a process or reset the latch. The controller and supervisor check the sender's credentials with `ConnectClientInfoExt` and reply NOT_AUTHORIZED otherwise. Stopping a dose and reading status stay open to every local process, because they cannot make the system less safe. Test: FI-23.
- **SR-20 (added 11 Dec), advisory AI isolation:** the incident analyst only reads recorded audit events and returns text. It has no code path to `/api/cmd` or the gateway, and its output is never parsed as a command. Test: bridge test "AI analyst cannot command the system", which uses a hostile local model whose output contains command JSON.
- **SR-15:** event logs are append-only for the session and survive a controller restart (a file on the QNX target).
