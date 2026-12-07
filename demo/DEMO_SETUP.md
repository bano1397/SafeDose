# Demo setup (do this before pressing record)

Every step below was run during the release audit on 2026-12-07. `scripts/demo_check.sh` passed 12/12 in both clean runs.

## 1. Start the QNX guest (terminal tab 1, keep it open)
```bash
cd /Users/sheharbano/Desktop/Shehar/QNX_Hackathon && vm/run-qnx-x86_64.sh
```
Wait for the `login:` prompt. SSH is forwarded to 127.0.0.1:2222.

## 2. Build and deploy (terminal tab 2)
```bash
cd /Users/sheharbano/Desktop/Shehar/QNX_Hackathon/SafeDose
```
```bash
scripts/build.sh && scripts/qnx_stack.sh stop && scripts/qscp.sh build/qnx/*
```

## 3. Start everything
```bash
scripts/run_demo.sh
```
It starts the QNX stack fresh (`start-fresh` clears the log and any latch), the SSH tunnel, the bridge and the dashboard, then prints `SafeDose dashboard: http://127.0.0.1:5173`.

## 4. Dry run (optional, takes about 90 s; it moves the system through faults)
```bash
scripts/demo_check.sh
```
Expect `SUMMARY total=12 pass=12 fail=0`. Then reset to a clean start for recording:
```bash
scripts/stop_demo.sh --qnx && scripts/run_demo.sh
```

## 5. A QNX terminal for the video (terminal tab 3)
```bash
scripts/qssh.sh
```
On the guest run `pidin -f an | grep -E "safedose|flowsensor"` and `cat /dev/flow0`.

## 6. Stop after recording
Press Ctrl-C in tab 2, or run:
```bash
scripts/stop_demo.sh --qnx
```

## Reset during recording
- The system is stuck latched: Fault Lab → "Reset restart latch".
- Anything else: `scripts/stop_demo.sh --qnx && scripts/run_demo.sh` (about 20 s).

## If QEMU or QNX fails while recording (backup plan)
1. Restart the guest (step 1) and repeat step 3. This normally takes under 2 minutes.
2. If the guest cannot be started on the day, do **not** fake a live run. Instead:
   - show the recorded session in **Incident Replay**, which only reads recorded data from real QNX runs and is labelled "Replay shows recorded data only";
   - show the raw test logs in `artifacts/test_reports/clean_run_4/`;
   - say on screen and in the narration: "This part is a replay of an earlier live QNX run."
3. Never present a replay or a log as a live run.
