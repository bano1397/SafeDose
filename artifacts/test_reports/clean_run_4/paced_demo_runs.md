# Paced demo runs (2026-12-07, about 15:35 to 15:45 PKT)

Each run started fresh with `scripts/stop_demo.sh --qnx && scripts/run_demo.sh`. A script in the browser clicked the dashboard's real buttons at the times given in `demo/DEMO_SCRIPT.md`; the clock starts at 0:25, when the dashboard appears in the script. Each check read the live QNX status through the bridge.

## Run 1
- PASS: validation reached AWAITING_ACK at 0:25 (needed by 0:40)
- PASS: dose rejected before ACK (NOT_READY) at 0:41
- PASS: ACK, then dose accepted, pump 50 mL/h at 0:49
- HARNESS MISS: kill sensor at about 1:00. The live poll missed SAFE_HOLD because it lasted 0.6 s. The QNX events show READY to SAFE_HOLD SENSOR_DOWN SR-8 and DOSE_STOPPED at +59.77 s, and SENSOR_UP at +60.37 s. The behaviour was correct. The check was changed to read the events for run 2, and the demo script now says SAFE_HOLD only flashes.
- PASS: recovery reached AWAITING_ACK, never READY, at 1:11 (needed by 1:30)
- PASS: disagreement gave SAFE_HOLD SR-16 at 1:35
- PASS: after clear fault, back to AWAITING_ACK at 1:48
- PASS: hung driver gave SAFE_HOLD with pump 0 at 1:53; recovery reached AWAITING_ACK at 2:00 (needed by 2:10)
- PASS: Audit Log filtered to SR-16 showed 6 rows at 2:21 (needed by 2:35)

## Run 2
All 10 checks PASS, with the event-based kill check: kill at 1:02, recovery at 1:10, disagreement at 1:33, clear at 1:47, hang at 1:50, hang recovery at 1:57, Audit Log at 2:21, end card at 2:45.

Conclusion: the system responds fast enough for every step of the 2:45 script, which is about 2:55 with title and end card. Narration speed is the only open timing factor; Shehar Bano times it when recording.
