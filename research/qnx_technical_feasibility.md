# QNX technical feasibility (verified against the installed SDP 8.0)

## How this was verified
1. Headers and symbols were searched in `qnx800/target/qnx/usr/include`.
2. A throwaway probe (`probe_feasibility.c`) was **compiled with qcc and run on the QNX 8.0 QEMU VM**.
3. The raw output is in `probe_run_output.txt`.

## Probe results (run on QNX 8.0.0 x86_64 in QEMU, 7 Dec 2026)
| Assumption | Result | Evidence |
|---|---|---|
| A resource manager can register `/dev/<name>` and serve `read()` | **VERIFIED** | `ls -l /dev/probe0` showed `cr--r--r--`; `cat /dev/probe0` printed the line `flow=12.5 status=OK` |
| `name_attach()` / `name_open()` with a `MsgSend` / `MsgReply` round trip | **VERIFIED** | server log `msg type=0x200 value=42`, client got reply=43 |
| The server learns when a client process dies or disconnects (`_PULSE_CODE_DISCONNECT`, -33) | **VERIFIED** | server log `pulse code=-33` after the client exited |
| `slay`, `pidin`, `on`, `use` and `slog2info` exist on the target | **VERIFIED** | shown in the probe output |
| A guest TCP server can be reached from the Mac through a QEMU `hostfwd` | **NOT YET VERIFIED** | Needs a VM restart with an extra hostfwd. Fallback: an `ssh -L` tunnel through the port-2222 SSH link, which already works. This is the first Phase 1 experiment. |
| `procmgr_event_notify` / death notification for the supervisor | header present, **not run** | Plan A instead: the supervisor is the parent, using `posix_spawn` + `waitpid` / `SIGCHLD`, plus the disconnect pulse. |

## Lessons the probe taught us (rules for the real code)
1. **`msg_t` is already a QNX type** in `sys/types.h`, so naming our struct `msg_t` breaks the build. Every SafeDose type uses the prefix `sd_`.
2. **Custom message types must be greater than `_IO_MAX` (0x1FF).** Type 0x100 is `_IO_CONNECT`, which `name_open()` also sends. Our probe message with type 0x100 was swallowed as a connect message. Every SafeDose message type is `_IO_MAX + n`, and the server also handles `_IO_CONNECT` explicitly.
3. **`SETIOV` takes a non-const pointer.** Reply buffers must be writable copies.

## APIs we plan to use (all found in the SDK headers)
| Purpose | API | Header |
|---|---|---|
| Resource manager | `dispatch_create_channel`, `iofunc_func_init`, `iofunc_attr_init`, `resmgr_attach`, `dispatch_context_alloc`, `dispatch_block`, `dispatch_handler`, `iofunc_read_verify`, `iofunc_write_verify`, `resmgr_msgget`/`resmgr_msgwrite`, `iofunc_devctl_default` | `sys/iofunc.h`, `sys/dispatch.h`, `sys/resmgr.h` |
| Custom device control | `devctl()` with `__DIOF` / `__DIOT` command codes | `devctl.h`, `sys/dcmd_misc.h` (to be checked in Phase 1) |
| Named IPC channel | `name_attach`, `name_open`, `name_close`, `MsgReceive`, `MsgReply`, `MsgError`, `MsgSend` | `sys/dispatch.h`, `sys/neutrino.h` |
| Pulses and timers | `MsgSendPulse`, `TimerCreate` / `timer_create` with `SIGEV_PULSE_INIT`, `TimerSettime` | `sys/neutrino.h`, `time.h`, `sys/siginfo.h` |
| Process management | `posix_spawn`, `waitpid`, `kill`; on the target, `slay` | `spawn.h`, `sys/wait.h` |
| Priorities | `pthread_attr_setschedpolicy(SCHED_FIFO)`, `pthread_setschedparam`, `pthread_mutexattr_setprotocol(PTHREAD_PRIO_INHERIT)` | `pthread.h`, `sched.h` |
| Logging | `slog2_register`, `slog2c`, `slog2f` (`libslog2.so` is present) | `sys/slog2.h` |
| Security policies (optional only) | `libsecpol.so` / `secpol/secpol.h` are present. Not planned for the MVP. | `secpol/secpol.h` |
| Networking | BSD sockets through io-sock (`libsocket` is in libc on QNX 8; to be confirmed when linking) | `sys/socket.h` |

- **Libraries:** the resource-manager and dispatch functions live in `libc` on QNX 8.0; the probe linked with no extra `-l`. Slog2 needs `-lslog2`.

## Build
- **Compile:** `qcc -Vgcc_ntox86_64 -Wall -Wextra -O2`, inside the `qnx-build` container, after sourcing `qnxsdp-env.sh`.
- **Make:** a plain Makefile for each component, plus a top-level `scripts/build.sh` that runs `docker exec`.
- **Host-side unit tests:** the pure state machine and validation module, written in portable C99, are also compiled with the Mac's clang. This gives fast unit tests. The same tests are then **compiled with qcc and run on QNX**, so the QNX result is what counts.

## QEMU limits
- x86_64 is fully emulated with TCG, so absolute timing is meaningless and is never published.
- Control periods are chosen generously: 100 ms for the sensor and the control loop.
- There is no graphics in the guest. The dashboard runs on the Mac and talks to the guest over the forwarded TCP or SSH link.
- QNX licence section 4.6(i): we publish only SafeDose's own functional results (see `official_rules.md`).

## Remaining proof-of-concept experiments, all in the first hours of Phase 1
1. TCP reachability of the guest through a new `hostfwd` (fallback: `ssh -L`).
2. Writing a custom `devctl` command code and the round trip of a structured sample.
3. Using a timer pulse to drive a 10 Hz loop in the emulated VM, checking our own loop's missed-period count.
4. Making `/data` (or `/tmp`) writable for persisting the event log, confirmed on the VM.
