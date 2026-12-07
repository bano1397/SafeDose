# Demo script (under 3 minutes; the rules require a public YouTube video under 3:00)

Recorded by Shehar Bano. Everything on screen is live: the QNX 8.0 guest in QEMU and the dashboard connected to it. Setup is in `DEMO_SETUP.md` and the pre-recording checks are in `DEMO_CHECKLIST.md`. The order below is the same sequence `scripts/demo_check.sh` verifies (D-01 to D-12).

| Time | Screen | Action | What you should see (verified) | Narration |
|---|---|---|---|---|
| 0:00 | Title card | — | "SafeDose. Restart is not recovery." | "Infusion pumps depend on sensor software. Restarting it after a crash is easy. Trusting it again is the hard part." |
| 0:10 | QNX terminal | `pidin -f an \| grep -E "safedose\|flowsensor"`, then `cat /dev/flow0` | four processes; one sample line | "This is QNX 8.0. The sensor is a real resource manager at /dev/flow0. Controller, supervisor and gateway are separate processes." |
| 0:25 | Dashboard, Overview | wait | SAFE_HOLD, then RECOVERY_VALIDATION counting to 50, then AWAITING_ACK (D-02) | "On start the controller trusts nothing. It counts 50 consecutive valid samples." |
| 0:40 | Safety Controls | Start dose 50 mL/h, 5 mL | REJECTED, NOT_READY (D-03) | "Even then it will not dose until a person acknowledges." |
| 0:48 | Safety Controls | Operator ACK, then Start dose | READY; ACCEPTED; pump 50 mL/h (D-04, D-05) | "Now it doses, and every decision is logged with its safety rule." |
| 1:00 | Fault Lab | Kill sensor driver | pump drops to 0 at once. SAFE_HOLD (SR-8) lasts under a second because the supervisor restarts the driver immediately, so it may only flash on Overview; the Recovery Timeline shows it clearly (D-06) | "Let's crash the driver. The pump stops at once." |
| 1:10 | Recovery Timeline | point at the READY to SAFE_HOLD row (SR-8), then wait about 5 s | RECOVERY_PENDING, VALIDATION, AWAITING_ACK, never READY (D-07) | "The supervisor restarted it, but the controller does not go back to READY by itself. Restart is not recovery." |
| 1:30 | Safety Controls, then Fault Lab | ACK, Start dose, then Sensor disagreement | SAFE_HOLD, SR-16 (D-08) | "Two channels that disagree: stop." |
| 1:42 | Fault Lab | Clear fault; wait; ACK; Start dose; then Hung driver | SAFE_HOLD, pump 0 (D-09, D-10) | "Worst case: the driver stops answering. My first design trusted a timeout to free the controller, but a hung driver never replies, so the call never finished. A watchdog thread stops the pump, and the supervisor kills and restarts the driver." |
| 2:10 | Overview / Timeline | wait | back to AWAITING_ACK (D-11) | "It recovers only through validation and a person." |
| 2:20 | Audit Log | filter rule SR-16 | the SENSOR_DISAGREE event (D-12) | "Every state change, reason and rule is recorded and can be replayed." |
| 2:35 | Terminal | `cat artifacts/test_reports/clean_run_4/fi_qnx_run.txt \| tail -1` | `SUMMARY total=24 pass=24 fail=0` | "All 24 fault-injection tests pass on QNX in QEMU." |
| 2:45 | End card | — | "Engineering simulation. Not a medical device. github.com/bano1397/SafeDose" | — |

Practise once: the waits after the kill and after the hang are the longest parts. Trim them in editing if needed, but do not speed up or alter what is on screen.

## Do not show
- The token, `.ssh-qnx`, the QNX licence or myQNX account pages.
- Any timing or performance number (QNX licence terms).
- Third-party logos or copyrighted music.
