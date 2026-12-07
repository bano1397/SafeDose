# Final video QA report (7 Dec 2026)

File: `demo/recording/exports/SAFEDOSE_FINAL_VIDEO_NO_VOICEOVER.mp4`

| Check | Result | Status | How checked |
|---|---|---|---|
| Duration | 2:52.30 (172.30 s), under 3:00 | VERIFIED | ffprobe (`evidence/final_ffprobe.txt`) |
| Resolution / aspect | 1920×1080, 16:9, captured natively at 1920×1080 (not upscaled) | VERIFIED | ffprobe; CDP capture size |
| Codec | H.264 High, yuv420p, 30 fps; AAC silent track | VERIFIED | ffprobe |
| File size | 14.9 MB | VERIFIED | ffprobe |
| Plays start to end | decodes fully with no errors | VERIFIED | `ffmpeg -v error -f null` full decode |
| Watched in full | every 2 s frame (86 frames) viewed on 4 timestamped sheets; key frames viewed at full resolution | VERIFIED WITH LIMITATIONS | Viewed as sampled frames, not in a media player in real time |
| Black gaps | none | VERIFIED | blackdetect |
| Long still stretches | only the 15 s title card (intended); nothing else still for 12 s or more | VERIFIED | freezedetect |
| Voice-over / music absent | max volume −91 dB (digital silence) | VERIFIED | volumedetect |
| All 10 scenes present, in order | title, QNX terminal, trust, human, crash, disagreement, frozen driver, audit, evidence, end | VERIFIED | frame sheets |
| Dashboard text readable | at 125% zoom, state banners, table rows and rule numbers legible at 1080p | VERIFIED | full-resolution crop at 2:01 |
| Terminal output readable | 27 px monospace on dark background | VERIFIED | frames at 0:22 and 2:38 |
| QNX demonstration genuine | live QNX stack; 13/13 live checks in the take log; `uname` shows QNX 8.0.0; `pidin` IDs match the supervisor panel | VERIFIED | `evidence/dashboard_take3_log.txt`, `evidence/terminal_qnx_take3_log.txt` |
| Hung-driver sequence visible | SAFE_HOLD, then RECOVERY_PENDING, then RECOVERY_VALIDATION, then AWAITING_ACK at 1:56–2:03; hang detections 0 → 1 at 2:05 | VERIFIED | frames and take log |
| Final test evidence visible | `SUMMARY total=24 pass=24 fail=0` at 2:36–2:44 | VERIFIED | frames; file content checked |
| Fake or placeholder footage | none. The terminal-style window shows real output, a disclosed choice (`VIDEO_EDITING_NOTES.md`) | VERIFIED WITH LIMITATIONS | review of the capture method |
| Prohibited information | no token, `.ssh-qnx`, licence, myQNX, analyst summary, Linux comparison or other company logos. SafeDose's own loop counters ("Control cycles / overruns / watchdog trips") are visible for about 7 s on Live Monitoring (0:38–0:45). These are counts, not timings. | VERIFIED WITH LIMITATIONS | frame review |
| End card | logo, "Stop safely. Earn trust back. Keep a human in charge.", github.com/bano1397/SafeDose (the real repository), "Engineering simulation, not a medical device" | VERIFIED | frame review |
| Claims supported | 50 samples (`sd_names.c:16`); ACK required (`sd_state.c`); watchdog 21 > control 20 (`safedose_ctl/main.c:40-41`); SR-8 on the kill, SR-16 on disagreement (live events); 24/24 in clean runs 1–4 | VERIFIED | code and reports |
| Medical claims | "Engineering simulation, not a medical device" on title, footer and end card; no certification claims | VERIFIED | frame review |

## Overall
**The video is ready for your voice-over.** No re-recording is needed. The only open items are your narration (see the note on scene 2 in `VOICEOVER_GUIDE.md`) and a final real-time watch in a media player after you add the voice.

## Re-export with logo (7 Dec 2026, take 3)
The QNX terminal and dashboard scenes were re-recorded (take 3) after your logo was added to the dashboard sidebar, favicon and README. 13/13 live checks passed again; `pidin` IDs (sensor 120533019, controller 120533020) match the supervisor panel. Scene times moved by under 0.1 s, so `VOICEOVER_GUIDE.md` times still hold. Re-checked: full decode OK, no black frames, only the title card still (freezedetect), max volume −91 dB, logo visible in every dashboard frame.
