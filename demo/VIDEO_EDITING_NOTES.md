# Video editing notes (7 Dec 2026)

## Tools
- **Recording:** headless Google Chrome (already installed), driven over the Chrome DevTools Protocol (`demo/recording/project/cdp.mjs`). `Page.startScreencast` saves every frame Chrome paints of the live page, at 1920×1080, with its capture timestamp. Why not OBS or QuickTime: OBS is not installed. Screen capture of the desktop would also record your whole Mac screen, including private windows, and needs a macOS permission.
- **Editing and export:** ffmpeg 8 (Homebrew), script `demo/recording/project/edit.sh`. Overlay graphics are made with Pillow (`make_overlays.py`).
- No paid software, no cloud services, no AI voice, no music.

## How each scene was captured
| Scene | Source | Genuine? |
|---|---|---|
| 1 Title | `demo/assets/title_card.png` (your logo) | still image |
| 2 QNX terminal | `raw/terminal_qnx_take3` | **Yes.** `uname -a`, `pidin …` and `cat /dev/flow0` were executed on the QNX guest over SSH (`scripts/qssh.sh`) during the recording, and their stdout was streamed live into a terminal-style page. The page is ours; the text is the real output (logged in `evidence/terminal_qnx_take3_log.txt`). It is not a recording of Terminal.app. |
| 3–8 Dashboard | `raw/dashboard_take3`: one continuous 124.3 s take | **Yes.** It is the live dashboard on the live stack (bridge, SSH tunnel, QNX gateway, QNX processes). Every click is a real click on the dashboard's own buttons. 13 live checks against the QNX status and events all passed (`evidence/dashboard_take3_log.txt`). |
| 9 Evidence | `raw/terminal_mac_take1` | **Yes.** `tail -1 artifacts/test_reports/clean_run_4/fi_qnx_run.txt` was run on the Mac, because the report file is stored in the repository. The caption says it is the saved output of the suite run on QNX. |
| 10 End | `demo/assets/end_card.png` | still image |

Scenes 2 and 3–8 were recorded in that order on the same fresh start, so the process IDs match: `pidin` shows sensor 120533019 and controller 120533020, and the Overview supervisor panel shows the same IDs. Scene 9 is a separate take, recorded on the same afternoon. The video is assembled from three takes plus two cards; it does not claim to be one uninterrupted session.

## Editing decisions
- No speed changes. Each take is rebuilt from its own frame timestamps (encoded takes run 14.97 s and 124.30 s, matching the times logged during recording).
- Teal outlines around the element being discussed were drawn in the page during recording (a CSS outline only; no data changed).
- The dashboard was shown at 125% zoom, for readability at 1080p.
- Overlays: a small numbered scene label at the bottom right for 4 s at each scene start; a caption on the terminal scenes.
- Transitions: a fade-in on the title and a fade-out on the end card; hard cuts elsewhere, so no state change is hidden.
- Audio: a silent stereo AAC track (48 kHz) only, so voice-over tools line up at 0:00.
- Takes 1 and 2 were replaced. Take 2 was re-recorded as take 3 (same script) only so the dashboard shows the new SafeDose logo in the sidebar and the terminal title bar shows the icon. Take 1 (`raw/dashboard_take1`, `raw/terminal_qnx_take1`) was replaced earlier: QA found the Recovery Timeline unchanged for about 20 s (1:08–1:30). Take 2 adds an Overview cut at 1:18. Take 1 is kept as raw evidence.

## Export settings
H.264 High, yuv420p, 1920×1080, 30 fps, CRF 17, preset slow, keyframe every 2 s, `+faststart`; AAC 128 kb/s, silent. Output: `demo/recording/exports/SAFEDOSE_FINAL_VIDEO_NO_VOICEOVER.mp4` (2:52.30, 14.9 MB).

## Files
- `raw/`: frame folders and encoded MP4s of every take (399 MB, git-ignored).
- `selected/`: `02_qnx_terminal.mp4`, `03-08_dashboard.mp4`, `09_evidence_terminal.mp4`.
- `project/`: `cdp.mjs`, `record_dashboard.mjs`, `record_terminal.mjs`, `make_overlays.py`, `overlays/`, `edit.sh`, `peek.mjs`.
- `evidence/`: take logs, the `run_demo` output for each take, shutdown check, ffprobe output.
- To rebuild: `demo/recording/project/edit.sh`.

## Limitations
- The terminal scenes are real command output in a terminal-style page, not footage of the macOS Terminal app.
- The headless browser draws the page the same way Chrome does, but it is not a recording of your visible desktop.
- The Audit Log screen shows the analyst panel's controls (no summary is generated or shown).

## Narrated version (8 Dec 2026)
Output: `demo/recording/exports/SAFEDOSE_FINAL_VIDEO_WITH_VOICEOVER.mp4` (2:55.5, 1080p, 18.4 MB), built by `project/edit_voice.sh` from the same takes plus Shehar Bano's recordings S1–S10 (copies in `audio/raw/`).
- Voice: noise reduction, loudness normalised to −16 LUFS, pauses over 0.55 s shortened, tempo 1.06 with pitch kept (to fit 3:00). No music, no AI voice.
- Timeline changed to fit the narration: title card 19 s; final terminal frame held 6 s; 3 s of unchanged Overview (take time 55–58 s) and the still tail of the dashboard take after 118.5 s cut; evidence 9 s; end card 11.5 s. No state change is cut; footage speed unchanged.
- QA: full decode OK, no black frames, −16.2 LUFS, peak −4.5 dB, no two clips overlap, the watchdog line lands on the live Safe hold (SR-8) frame at 2:04.
- 11 Dec: the words "the pump kept running" were cut from clip 7 (the saved failing run shows the frozen driver was never detected, but not the pump running), and clip 7 starts 1.6 s later so "Now a higher-priority watchdog…" still lands on the live Safe hold. Re-exported in standard (TV) colour range. Still 2:55.5.
