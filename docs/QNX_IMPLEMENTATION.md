# QNX implementation

Every program below is built with `qcc -Vgcc_ntox86_64` from QNX SDP 8.0 and runs on QNX 8.0 in a QEMU x86_64 virtual machine. No hardware was used.

## QNX features used, and where

| QNX feature | Where | Why it matters here |
|---|---|---|
| Resource manager (`resmgr_attach`, `iofunc_*`, `dispatch_*`) | `qnx/flowsensor/main.c` | The sensor is a real device path, `/dev/flow0`, like a real driver. It runs as an ordinary user process that can crash and be restarted without touching the kernel. |
| `devctl()` with `__DIOF` / `__DIOT` / `__DION` commands | flowsensor, controller, supervisor, gateway | Binary sample transfer (`DCMD_SD_GET_SAMPLE`), fault injection, ping, pump target. |
| `read()` / `write()` on the device | flowsensor | `cat /dev/flow0` shows the latest sample; `echo "fault stale" > /dev/flow0` injects a fault from the shell. |
| `_RESMGR_NOREPLY` | flowsensor `hang` fault | Simulates a driver that stops replying. |
| Synchronous message passing (`name_attach`, `name_open`, `MsgSend`, `MsgReceive`, `MsgReply`, `MsgError`) | controller and supervisor servers, gateway and CLI clients | Typed request/reply protocol (`qnx/common/sd_ipc.h`). Custom message types start above `_IO_MAX`; servers answer the `_IO_CONNECT` that `name_open()` sends first. |
| Pulses (`MsgSendPulse`, `pulse_attach`, `SIGEV_PULSE_INIT`) | supervisor to controller; timers | SENSOR_DOWN / SENSOR_UP / SENSOR_UNAVAILABLE / LATCH_CLEARED notifications, and the 10 Hz ticks. |
| `_PULSE_CODE_DISCONNECT` + `ConnectDetach` | controller, supervisor | Clean up server connections when a client process dies. |
| `timer_create` + `timer_settime` on `CLOCK_MONOTONIC` | flowsensor, controller, supervisor | Periodic control loop driven by kernel timer pulses, not by `sleep()`. |
| Kernel timeouts (`TimerTimeout` on SEND and REPLY) | controller, supervisor, gateway, CLI | A blocked IPC call is bounded where the server cooperates. |
| `SCHED_FIFO` priorities | controller: watchdog 21, control 20, server 15 | The safety loop and its watchdog outrank command handling. |
| Priority-inheritance mutex (`PTHREAD_PRIO_INHERIT`) | controller `g_mx` | The low-priority server thread cannot block the control thread through priority inversion. |
| `posix_spawn` + `waitpid(WNOHANG)` | supervisor | Starts and watches its children; a crash is seen on the next 100 ms tick. |
| `slog2` system logger | all programs (`qnx/common/sd_log.c`) | Read with `slog2info -b safedose_ctl` etc. |
| `io-sock` TCP sockets | gateway | Dashboard link; the safety processes never touch the network. |

## A design mistake found by testing (FI-12)
The first version relied on `TimerTimeout` alone to bound the `devctl()` call to the sensor. Fault-injection test FI-12 (hung driver) failed: the controller stayed REPLY-blocked, and the supervisor's PING blocked as well, so the frozen driver was never detected or restarted (`hangs=0->0` in `artifacts/test_reports/fi_qnx_run1_before_fixes.txt`).

The reason, as the QNX documentation describes it: the resource-manager framework creates its channel with `_NTO_CHF_UNBLOCK`. When a client's timeout fires, the kernel sends the server an unblock pulse and the client stays REPLY-blocked until the server answers it. A hung driver never answers. Our design mistake was to expect a client-side timeout alone to bound a call into a driver that has stopped working.

The fix uses QNX's process and thread model instead of trusting the blocked call:
1. **Controller watchdog thread** (priority 21, above the control thread). If no control cycle has completed for 300 ms, it records a sensor I/O failure itself, which puts the controller in SAFE_HOLD and the pump at 0 (new rule SR-17).
2. **Supervisor PING thread.** The PING that may block runs in its own thread. The supervisor's main loop only watches how long it has been outstanding and, after 500 ms, kills the driver with SIGKILL. The kernel then unblocks every client of the dead driver, and the normal restart and recovery path runs.

After the fix FI-12 passes, and the whole suite passes (`artifacts/test_reports/fi_qnx_run.txt`). The failing runs are kept as evidence in `artifacts/test_reports/fi_qnx_run1_before_fixes.txt` and `fi_qnx_run3_before_sup_fix.txt`.

## A second bug found by testing (FI-20, release audit)
To stop an unsupervised controller, the first version checked whether `getppid()` had changed. In our test that check never fired after the supervisor was killed, so the orphaned controller stayed in READY and kept infusing. We did not investigate why; we replaced the indirect check with a direct one. FI-20 caught it. The final code checks directly whether the original parent is alive, with `kill(ppid, 0)` returning `ESRCH`. The controller and sensor then stop and exit.

## Processes

| Process | Threads | Talks to |
|---|---|---|
| `flowsensor` | 1 (dispatch loop) | serves `/dev/flow0` |
| `safedose_ctl` | main (signals), control, watchdog, server | `/dev/flow0` (devctl), name `safedose_ctl` |
| `safedose_sup` | main (dispatch of messages and 10 Hz tick), ping | spawns flowsensor and safedose_ctl; name `safedose_sup` |
| `safedose_gw` | 1 (`select` loop) | TCP 7100; IPC clients of ctl and sup |
| `sd_cli` | 1 | test and operator tool |

## Licence note
In line with the QNX licence terms that QNX staff explained in the Devpost discussion, this project publishes no QNX performance figures, no kernel latency or jitter figures, and no QNX-versus-other-OS comparisons. Counts in the test reports (samples, restarts, overruns of SafeDose's own loop) are functional results of SafeDose itself in QEMU.
