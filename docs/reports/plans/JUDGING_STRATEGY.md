> Planning document written before implementation (7 Dec 2026). Some paths and names changed during the build; the README and `docs/` describe the final system.

# Judging strategy

> Planning document written before implementation. Some names and paths changed during the build; the docs in `docs/` describe the final code.

The four criteria have equal weight. Ties are broken on Technological Implementation first.

| Criterion | How SafeDose scores | Proof we hand the judges |
|---|---|---|
| **Technological Implementation** | Four native QNX processes: a real resource manager, named-channel message passing, pulses (timer, supervisor, disconnect), devctl, a supervised `posix_spawn` restart, SCHED_FIFO and priority inheritance. Built with `-Werror`. Tests run on QNX. | `docs/qnx_technology_mapping.md` (file, function, test for each technology); the video shows `ls /dev/flow0`, `cat /dev/flow0`, `pidin`, `slay`; test reports |
| **Design** | A full operator product: the Safety Command Center, a clear state model, alerts, Incident Replay with plain-English explanations, OFFLINE honesty, the disclaimer | Screenshots and video; the replay walkthrough |
| **Potential Impact** | Medical devices are a core QNX market. The FDA cites software problems among about 56k infusion-pump adverse event reports (2005–2009). The microkernel's driver isolation is *why* QNX fits. | `research/problem_validation.md` (sourced); a short "Why QNX" section in the README and Devpost text |
| **Innovation & AI Creativity** | "Restart is not recovery": a validation window plus operator acknowledgement. An explainable replay. Deterministic safety, with AI kept deliberately *out* of the control path (and an optional advisory-only explainer). | The state diagram; FI-06..FI-11 results |

## Bonus prizes
- **Target:** Best use of QNX-specific Technologies, because the resource manager, message passing, pulses and microkernel isolation are the core of the project.
- **Codelab:** possible only if it is done by 15 Dec. Only one bonus prize can be won per project anyway.

## Presentation rules
- The video is 2:45 or less. Open with the problem in one sentence, then show QNX on screen within 20 seconds, then do the live `slay` → SAFE HOLD → replay.
- Every claim in the Devpost text points to a file path or a video timestamp. Judging may be AI-assisted, so the evidence is written out explicitly.
- No timing figures. The disclaimer appears in the first and last seconds of the video.
