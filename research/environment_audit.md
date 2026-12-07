# Environment audit

Done on 7 Dec 2026 with read-only checks. The VM was booted earlier the same day.

## Host
| Item | Verified value |
|---|---|
| Machine | Apple M5 MacBook Air, 10 cores, 16 GB RAM, arm64 |
| macOS | **27.2.1** (the prompt said 26.3, which is out of date) |
| Node.js / npm | v24.23.0 / 11.21.3 |
| Java | OpenJDK 21.0.11 |
| Python | 3.14.7 |
| Docker / Compose | 29.6.2 / v5.3.1 |
| QEMU | 11.1.4, from Homebrew |
| Free disk | **17 GB** (96% used). This is a constraint. |
| Git | `QNX_Hackathon` is not a git repository yet |

## QNX toolchain
- **SDP location:** `QNX_Hackathon/qnx800/` (3.6 GB). The container sees it as `/work/qnx800`.
- **Environment script:** `qnx800/qnxsdp-env.sh`.
- **Compiler:** `qcc` with `gcc 12.2.0` targets. The target we use is `gcc_ntox86_64`; `ntoaarch64le` and the C++ variants are also installed.
- **Full version string:** `ntox86_64-gcc (QNX8.0.0-ra7e8d3cd2255…-1008) 12.2.0`.
- **Software Center:** `QNX_Hackathon/qnxsoftwarecenter/` (207 MB), the Linux command-line edition.
- **Licence:** activated in the container's `/home/sheharbano/.qnx/license`.
  - Do **not** delete the `qnx-build` container, or the licence will need activating again.
  - The licence key is never written to project files.

## Docker
- **Container:** `qnx-build`, status Up, built from image `qnx800-lean` (781 MB). This is Ubuntu 22.04 for amd64, emulated on Apple Silicon.
- **Mount:** only `QNX_Hackathon` is mounted, at `/work`.
- **Image files:** `tools/qnx-docker/` holds the `Dockerfile`, `build-image.sh`, `create-container.sh` and `install-sdp.sh`.
- **Volumes:** Docker holds 20 volumes and many images from other projects. They are not touched.

## QEMU VM
- **Image:** `vm/qemu-x86_64/output/` with `ifs.bin` and `disk-qemu.vmdk` (231 MB in total). It was built by `mkqnximage --type=qemu --arch=x86_64 --hostname=qnxdemo`.
- **Boot script:** `vm/run-qnx-x86_64.sh`, using TCG emulation (no KVM on macOS).
  - Settings: 2 vCPU, 1 GB RAM, `-nographic`.
  - Networking: user-mode NAT. The guest is at `10.0.2.15`.
  - Port forward: `127.0.0.1:2222` on the Mac to port 22 on the guest.
- **Running now:** pid 19495, listening on 127.0.0.1:2222.
- **aarch64 image (`vm/qemu-aarch64`):** this **fails to build** because the `startup-qemu-virt` BSP is missing. It is not used.

## SSH
- **Key:** `QNX_Hackathon/.ssh-qnx/id_ed25519`, made for this VM only. It is git-ignored and must never be committed.
- **Login command:** `ssh -i .ssh-qnx/id_ed25519 -p 2222 root@127.0.0.1` works.
- **Tools on the target:** `slay`, `pidin`, `on`, `use` and `slog2info` are all present.

## Hello world
- **Files:** `hello/hello.c` and `hello/hello-x86_64`.
- **Output on the VM:** "Hello from QNX 8.0.0 (x86pc)".
- **Proof file:** `research/03_hello_world_proof.txt` in the parent folder.

## Ports on the Mac
| Port | Status |
|---|---|
| 2222 | in use by QEMU (SSH forward) |
| 5173 | free |
| 7001 | free |
| 8787 | free |
| 7000 | **busy** (another app) |
| 8080 | **busy** (another app) |

Planned use:
- **8787** for the local bridge (HTTP and Server-Sent Events).
- **7100** for a new QEMU forward from the Mac to the SafeDose gateway on the guest. 7100 was not checked yet; it gets checked during Phase 1.

## Existing notes
- `QNX_Hackathon/research/01..04_*.md`
- `QNX_Hackathon/plans/01_five_ideas.md`
- `NEW_SESSION_PROMPT.md`, written by Shehar Bano and left untouched.

## Phase 0 changes made
- The `SafeDose/research`, `SafeDose/docs` and `SafeDose/plans` folders, containing documents only.
- A throwaway probe (`SafeDose/research/probe_feasibility.c`), compiled into `.cache/` and run in the guest's `/tmp`.
- No working scripts, images or containers were modified.
