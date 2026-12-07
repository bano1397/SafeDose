# Demo checklist

## Before recording
- [ ] QEMU guest running, `login:` prompt visible (DEMO_SETUP step 1)
- [ ] `scripts/build.sh` succeeded with no warnings
- [ ] `scripts/run_demo.sh` printed the dashboard URL
- [ ] Dashboard shows the live link (no grey "not live" banner)
- [ ] Optional dry run `scripts/demo_check.sh` gave 12/12, then a restart with `stop_demo.sh --qnx && run_demo.sh`
- [ ] Browser zoom 110 %, terminal font 16 pt or larger, 1920x1080
- [ ] No token, SSH key, licence or personal tab visible; notifications off
- [ ] No timing or performance numbers anywhere on screen

## During recording (each step's expected result is in DEMO_SCRIPT.md)
- [ ] Processes shown on QNX with `pidin`
- [ ] Validation to AWAITING_ACK
- [ ] Dose rejected before ACK, accepted after
- [ ] Driver kill: SAFE_HOLD, pump 0, recovery stops at AWAITING_ACK
- [ ] Sensor disagreement: SAFE_HOLD, SR-16
- [ ] Hung driver: SAFE_HOLD, pump 0, recovery
- [ ] Audit Log shows the events with rules
- [ ] Test summary shown from the clean run report

## After recording
- [ ] `scripts/stop_demo.sh --qnx`
- [ ] Video under 3:00
- [ ] If any part was a replay, it is labelled on screen as a replay
- [ ] Upload to YouTube as public (you do this)
