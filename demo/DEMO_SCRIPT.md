# SafeDose video script (target 2:50, hard limit under 3:00)

Recorded and narrated by Shehar Bano. Everything on screen is live: QNX 8.0 in QEMU and the dashboard connected to it. Setup is in `DEMO_SETUP.md`; check `DEMO_CHECKLIST.md` before recording.
The steps and timings below were run twice at this pace on 7 Dec 2026 (`artifacts/test_reports/clean_run_4/paced_demo_runs.md`). The system was always ready before the next cue.

Speak calmly, about 140 words a minute. **Bold** words are the ones to stress.

---

## 0:00–0:15 · The hook
**Show:** `demo/assets/title_card.png` (the SafeDose logo on navy, with "Restart is not recovery." and "Engineering simulation · not a medical device").

**Say:**
> "An infusion pump drips medicine into a patient's vein. It trusts a flow sensor, and the sensor's software can crash. Most systems just restart it and carry on. But a restarted sensor isn't a **trusted** sensor. I'm Shehar Bano, and this is SafeDose."

## 0:15–0:30 · Proof it is QNX
**On-screen caption (optional):** "QNX 8.0: sensor driver · safety controller · supervisor · gateway".
**Show:** the QNX terminal. Type `pidin -f an | grep -E "safedose|flowsensor"`, then `cat /dev/flow0`.

**Say:**
> "This is **QNX 8.0**, and four separate QNX processes make up the safety system: a **sensor driver**, a real resource manager at /dev/flow0; a **safety controller** that decides when the pump may run; a **supervisor** that restarts anything that fails; and a **gateway** to the dashboard. The safety decisions are made here, on QNX. The dashboard only displays them."

## 0:30–0:45 · Trust is earned
**Show:** the dashboard Overview. The state reads **Awaiting operator ACK**, with validation at 50/50.

**Say:**
> "At start-up the controller trusts nothing. The sensor has to deliver **fifty valid readings in a row**, and then a person has to agree."

## 0:45–1:00 · A human decides
**Show:** Safety Controls. Click **Start dose**: REJECTED, NOT_READY. Click **Acknowledge**, then **Start dose**: ACCEPTED, pump at 50 mL/h.

**Say:**
> "Without that acknowledgement, dosing is **refused**. With it, the pump runs. Every decision is logged with the safety rule that made it."

## 1:00–1:30 · Crash the driver (the key moment)
**Show:** the Fault Lab. Click **Kill sensor driver**. Then open the **Recovery Timeline** and point at the READY → SAFE_HOLD row (SR-8). Wait until it reads Awaiting operator ACK.

**Say:**
> "Now let's crash the sensor driver. The simulated pump stops **at once**, and the supervisor restarts the driver automatically. Most systems would resume therapy right here. SafeDose **doesn't**. The new driver must earn trust again, and the system stops at 'awaiting operator', never READY by itself. **Restart is not recovery.**"

## 1:30–1:45 · A sensor that lies
**Show:** Acknowledge, then Start dose. Fault Lab → **Sensor disagreement**. The state shows SAFE_HOLD, SR-16.

**Say:**
> "A crash is easy to see. A sensor that gives **wrong numbers** is harder. Two channels measure the same flow. When they disagree, SafeDose stops. It doesn't guess which one is right."

## 1:45–2:15 · The hardest failure: a frozen driver
**Show:** **Clear fault**, wait for Awaiting ACK, then Acknowledge, Start dose, Fault Lab → **Hung driver**. The state shows SAFE_HOLD with pump 0. Then open the **Recovery Timeline** and let it show the whole story on one screen: READY → SAFE_HOLD → RECOVERY_PENDING → VALIDATION → AWAITING_ACK, and **not** READY. Overview → Supervisor shows "Hang detections" go up by one. This is the centrepiece: give it the most screen time.

**Say:**
> "The worst failure is silence: a driver that freezes and never answers. My first design trusted a timeout, and my own test caught it failing: the frozen driver was never detected. Now a **higher-priority watchdog thread** stops the pump, and the supervisor **kills and restarts** the frozen driver. I found that bug by testing, and I kept the failing run as evidence."

## 2:15–2:35 · Every decision is accountable
**Show:** the Audit Log. Filter by rule **SR-16**. Briefly scroll the Recovery Timeline.

**Say:**
> "Every state change, every reason and every safety rule is recorded. You can filter it, export it and replay any incident, so after a failure you know exactly **what happened and why**."

## 2:35–2:45 · Evidence
**Show:** the terminal: `tail -1 artifacts/test_reports/clean_run_4/fi_qnx_run.txt`, which prints `SUMMARY total=24 pass=24 fail=0`.

**Say:**
> "Twenty-four fault and recovery tests pass on QNX, from four clean builds, with the same results every time."

## 2:45–2:52 · Close
**Show:** `demo/assets/end_card.png` (logo, "Stop safely. Earn trust back. Keep a human in charge.", the GitHub link, "Engineering simulation, not a medical device").

**Say:**
> "Software will fail. What matters is what the system does **next**. SafeDose: stop safely, earn trust back, keep a human in charge."

---

## Assets
- Logo: `demo/assets/safedose_icon.png` (icon) and `safedose_logo_sheet.png` (wordmark sheet), both generated with ChatGPT images by Shehar Bano.
- Devpost thumbnail (3:2): `demo/assets/devpost_thumbnail.png`.

## Claims checked against code and evidence (7 Dec 2026)
- 50 consecutive valid samples: `qnx/common/sd_names.c:16` (SR-11).
- ACK required: `sd_state.c` returns to READY only from AWAITING_ACK.
- Watchdog is higher priority: `PRIO_WATCHDOG 21` > `PRIO_CONTROL 20` (`qnx/safedose_ctl/main.c:40`).
- 24/24 fault tests in four clean runs: `artifacts/test_reports/clean_run_1..4/fi_qnx_run.txt`.
- No restart time or other timing figure is spoken (QNX licence).

## Visual rhythm
Terminal only at 0:15–0:30 and 2:35–2:45; everything else is the dashboard. Switch screen at least every 15 s.

## Timing tips
- The narration is about 370 words, roughly 2:40 spoken at 140 words a minute; most of it plays over the on-screen actions. If you run long, cut the 0:15 sentence "The dashboard only displays them" first, then the replay sentence at 2:15.
- The two waits (after the kill and after the hang) last about 5–8 s each. Keep talking over them; do not speed up the footage.
- After the kill, SAFE_HOLD shows for under a second, so point to it on the Recovery Timeline rather than the Overview.

## Do not show or say
- The token, `.ssh-qnx`, the QNX licence or any myQNX page.
- Any timing or speed figures. Don't dwell on the cycle or overrun counters in Live Monitoring. Never compare QNX with Linux.
- The AI analyst (its summaries can be wrong).
- Music you don't own, or other companies' logos.
- "Certified", "clinically safe" or "ready for hospitals".


Note (11 Dec): the video shows the 24/24 result of clean run 4, as recorded. One fault-injection test (FI-23) was added later; the latest run (clean run 6) passed 25/25.
