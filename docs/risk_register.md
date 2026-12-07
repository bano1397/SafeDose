# Risk register

L = likelihood, I = impact (H/M/L).

| # | Risk | L | I | Mitigation |
|---|---|---|---|---|
| R1 | QNX API incompatibility or misuse | L | H | The core APIs were already proven on the VM (probe). Every new API is checked in the headers and tested on the VM before it is relied on. Known pitfalls: `msg_t` name clash; message types must be above `_IO_MAX`. |
| R2 | Cross-compilation failures | L | M | qcc works. `-Werror` from day 1. Builds are small and incremental. |
| R3 | The Mac cannot reach the guest over TCP | M | H | First Phase 1 experiment. Fallbacks: an `ssh -L` tunnel on 2222 (already works), and as a last resort the bridge polls over SSH. |
| R4 | Resource-manager complexity (devctl, write parsing) | M | M | Text `write` commands come first and `devctl` second, keeping the read path simple. Follow the official `/dev/sample` skeleton. |
| R5 | Process recovery bugs (zombie children, restart loops) | M | H | The supervisor is the parent and calls `waitpid` with WNOHANG. Restart count and backoff are unit-tested. FI-10 tests restart-loop protection. |
| R6 | Slow emulated QEMU causes false STALE events | M | M | Generous 100 ms periods and a 300 ms stale threshold. Our own missed-period counter is measured early. Thresholds are tuned once and documented. These are SafeDose numbers, not QNX numbers. |
| R7 | Dashboard integration slips | M | M | The bridge protocol is fixed on day 3. The UI is built against a recorded real event file labelled MOCK, then switched to live. Polish happens last. |
| R8 | Deadline: solo build, Codegeist in parallel (23 Dec) | H | H | Daily cut lines (see the roadmap). The codelab and AI summary are dropped first. A feature freeze on 13 Dec keeps the submission date of 14 Dec. |
| R9 | Disk space (17 GB free) | M | M | No new VM images. `node_modules` is kept small (Vite and React only). Usage is checked each day. 5 GB is kept free. |
| R10 | Licence: publishing QNX evaluations (section 4.6(i)) | M | H | Only SafeDose functional results are published, labelled as QEMU. No QNX timing figures and no comparisons. Reviewed before publishing. |
| R11 | Medical misrepresentation | M | H | A disclaimer in the README, dashboard and video. Words like "safe", "certified" and "clinical" are used carefully. No IEC/FDA claims. |
| R12 | Disqualification: no QNX evidence, private repo, missing licence, video over 3:00 | L | H | `FINAL_CHECKLIST.md`. The video is timed at 2:45 or less. A JUDGING_EVIDENCE file maps each claim to a file, function and video timestamp. |
| R13 | QNX SDK or licence data leaked into the repo | L | H | The `.gitignore` is checked before the first commit. A pre-publish `git ls-files` review. The licence key appears in no file. |
| R14 | The VM or container breaks (licence tied to the container) | L | H | The container is never deleted. Backups of the image and scripts are made before any change. |
| R15 | Overlap with another entrant's medical project | L | M | Our edge is "restart is not recovery" plus replay. Discussions are checked again on 13 Dec. |
| R16 | QEMU hostfwd change breaks the working boot script | L | M | The script is backed up as `run-qnx-x86_64.sh.bak` before editing. The new port is added and nothing else changes. |
