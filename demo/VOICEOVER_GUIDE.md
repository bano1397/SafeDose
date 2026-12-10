# Voice-over guide for `SAFEDOSE_FINAL_VIDEO_NO_VOICEOVER.mp4`

Video: `demo/recording/exports/SAFEDOSE_FINAL_VIDEO_NO_VOICEOVER.mp4`. It runs 2:52.3, is silent, and has no music.
Narrator: Shehar Bano. The wording below is the script from `demo/DEMO_SCRIPT.md`, unchanged in meaning.
Pace: calm, about 140 words a minute. **Bold** = stress. "/" = short pause (about 0.5 s). "//" = longer pause (about 1 s).
The "on screen" times below are where things really happen in the exported video, from the recording logs.

| # | Video time | On screen (actual) | Narration | Spoken length |
|---|---|---|---|---|
| 1 | 0:00–0:15 | Title card | "An infusion pump drips medicine into a patient's vein. / It trusts a flow sensor, and the sensor's software can crash. / Most systems just restart it and carry on. // But a restarted sensor isn't a **trusted** sensor. // I'm Shehar Bano, and this is SafeDose." | about 14 s |
| 2 | 0:15–0:30 | QNX terminal: `uname -a` (QNX 8.0.0), `pidin` shows 4 processes, `cat /dev/flow0` | "This is **QNX 8.0**, / and four separate QNX processes make up the safety system: / a **sensor driver**, a real resource manager at /dev/flow0; / a **safety controller** that decides when the pump may run; / a **supervisor** that restarts anything that fails; / and a **gateway** to the dashboard. // The safety decisions are made here, on QNX. The dashboard only displays them." | about 22 s: **too long for 15 s**; see the note below |
| 3 | 0:30–0:45 | 0:30 Overview "Awaiting operator ACK" (highlighted); 0:38 Live Monitoring "50 / 50 consecutive valid samples" | "At start-up the controller trusts **nothing**. / The sensor has to deliver **fifty valid readings in a row**, // and then a person has to agree." | about 9 s |
| 4 | 0:45–1:00 | 0:47 Start dose REJECTED (NOT_READY); 0:51 Acknowledge; 0:53 Start dose ACCEPTED, pump 50 mL/h | "Without that acknowledgement, dosing is **refused**. // With it, the pump runs. / Every decision is logged with the safety rule that made it." | about 9 s |
| 5 | 1:00–1:30 | 1:01 Kill sensor driver; 1:02 Recovery Timeline with READY → SAFE_HOLD (SR-8) highlighted; 1:07 AWAITING_ACK; 1:18 Overview shows supervisor "Sensor restarts" and still "Awaiting operator ACK" | "Now let's crash the sensor driver. // The simulated pump stops **at once**, / and the supervisor restarts the driver automatically. / Most systems would resume therapy right here. // SafeDose **doesn't**. / The new driver must earn trust again, / and the system stops at 'awaiting operator', never READY by itself. // **Restart is not recovery.**" | about 22 s. Room to breathe: leave pauses at 1:07 and before the last line. |
| 6 | 1:30–1:45 | 1:30 ACK, Start dose; 1:33 Sensor disagreement; 1:35 Overview "Safe hold", SR-16 highlighted | "A crash is easy to see. / A sensor that gives **wrong numbers** is harder. / Two channels measure the same flow. // When they disagree, SafeDose **stops**. / It doesn't guess which one is right." | about 13 s |
| 7 | 1:45–2:15 | 1:45 Clear fault; 1:51 AWAITING_ACK; 1:53 ACK and dose; 1:55 Hung driver; 1:56 Safe hold, pump 0; 1:59 Recovery Timeline: SAFE_HOLD → RECOVERY_PENDING → RECOVERY_VALIDATION → AWAITING_ACK (2:03); 2:05 Overview "Hang detections 1" | "The worst failure is **silence**: / a driver that freezes and never answers. // My first design trusted a timeout, / and my own test caught it failing: the frozen driver was never detected. // Now a **higher-priority watchdog thread** stops the pump, / and the supervisor **kills and restarts** the frozen driver. // I found that bug by testing, and I kept the failing run as evidence." | about 25 s. **Live wait:** 1:45–1:51 is real recovery time; keep talking over it. Start the sentence "Now a higher-priority watchdog…" when Safe hold appears (about 1:56). |
| 8 | 2:15–2:35 | 2:15 Audit Log filtered to SR-16, SENSOR_DISAGREE row highlighted; 2:26 Recovery Timeline "State changes" | "Every state change, every reason and every safety rule is recorded. / You can filter it, export it and replay any incident, // so after a failure you know exactly **what happened and why**." | about 12 s. There are 8 s of free time here, so slow down. |
| 9 | 2:34–2:44 | Mac terminal: `tail -1 …clean_run_4/fi_qnx_run.txt` gives `SUMMARY total=24 pass=24 fail=0`; caption "Saved output of the fault-injection suite run on QNX (clean run 4)" | "Twenty-four fault and recovery tests pass on QNX, / from four clean builds, / with the same results every time." | about 7 s |
| 10 | 2:44–2:52 | End card | "Software will fail. // What matters is what the system does **next**. // SafeDose: stop safely, earn trust back, keep a human in charge." | about 8 s; finish before 2:52 |

## Scene 2 is longer than its slot (read this)
The scene 2 narration is about 22 s, but the terminal shows for 15 s. Choose one:
- **(a) Recommended:** start scene 2's narration at 0:13, as the title card fades, and let the last sentence, "The safety decisions are made here, on QNX. The dashboard only displays them.", run over the first 6 s of scene 3. Scene 3's narration is short (9 s), so it still fits before 0:45.
- **(b)** Drop the last sentence of scene 2 (the script's first suggested cut).
Either way the meaning is unchanged.

## Totals
About 370 words, about 2:40 spoken, over a 2:52 video. Most narration plays over real on-screen actions; the free spots are 1:07–1:18, 1:40–1:45 and 2:20–2:34.

## Recording order (recommended)
1. Watch the silent video once with this guide open.
2. Record scene by scene as separate files (`s01.m4a` … `s10.m4a`) in a quiet room, with the microphone about 15 cm away. Leave 1 s of silence before and after each.
3. Place each clip at the "Video time" start above, in iMovie or another editor (iMovie: drag the MP4 in, then drop each clip under the video at its time). Or record in one pass while the video plays muted on screen.
4. Check that no clip runs past the next scene's start, and that the last word ends before 2:52.
5. Export as 1080p MP4 and check the length is under 3:00.
6. A local ffmpeg command to replace the silent track with one finished narration file is in `demo/recording/audio/README.md`.

## Never say
"certified", "clinically safe", "ready for hospitals", any timing or speed figures, or comparisons with Linux.


Note (11 Dec): the video shows the 24/24 result of clean run 4, as recorded. One fault-injection test (FI-23) was added later; the latest run (clean run 6) passed 25/25.
