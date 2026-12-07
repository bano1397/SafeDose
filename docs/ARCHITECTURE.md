# Architecture

```
 QNX 8.0 guest (QEMU x86_64)                                     Mac (host)
 ┌───────────────────────────────────────────────────────┐
 │ safedose_sup  (supervisor)                             │
 │   posix_spawn / waitpid / PING thread / restart policy │
 │      │ spawns            │ spawns        pulses ▼      │
 │ ┌────▼──────┐  devctl  ┌─▼────────────────────────┐    │
 │ │flowsensor │◄─────────┤ safedose_ctl             │    │
 │ │/dev/flow0 │ sample,  │  control thread (FIFO 20)│    │
 │ │ resmgr    │ target   │  watchdog    (FIFO 21)   │    │
 │ └───────────┘          │  server      (FIFO 15)   │    │
 │                        │  state machine + audit   │    │
 │                        └──────────▲───────────────┘    │
 │                                   │ MsgSend (allow-list)│
 │                        ┌──────────┴───────┐            │      ssh -L        ┌──────────┐  SSE/HTTP  ┌───────────┐
 │                        │ safedose_gw      │◄──TCP 7100─┼────────────────────┤ bridge   ├───────────►│ dashboard │
 │                        │ HMAC auth, JSON  │            │   127.0.0.1:17100  │ Node     │ 127.0.0.1  │ React     │
 │                        └──────────────────┘            │                    │ :8787    │            │ :5173     │
 └───────────────────────────────────────────────────────┘                    └──────────┘            └───────────┘
```

## Principles
1. **The controller decides.** Only `safedose_ctl` can turn the pump on, and only in READY. The supervisor restarts processes but never declares the system safe. The gateway, bridge, dashboard and the optional AI analyst have no control path except requests that the controller checks.
2. **Restart is not recovery.** A restarted sensor or controller always comes back in SAFE_HOLD and must pass 50 consecutive valid samples plus an operator ACK.
3. **Do not trust a blocked call.** Liveness is checked from outside the call that may block (watchdog thread, separate PING thread, process death through `waitpid`).
4. **Pure core, thin shell.** Validation, the state machine, the restart policy and the audit log are OS-independent C (`qnx/common/`). They are unit-tested on the Mac and on QNX. The QNX programs only move data in and out.
5. **Everything leaves a trace.** Every decision is an event with a reason code and an SR rule number, written to `/data/safedose/events.log` and to `slog2`.

## Data flow of one control cycle (10 Hz)
1. Kernel timer pulse wakes the control thread.
2. `devctl(GET_SAMPLE)` on `/dev/flow0` with a kernel timeout.
3. `sd_validate()`: size, version, CRC, sequence, freshness, flags, range, A/B agreement, rate of change.
4. `sd_ctl_on_sample()`: state machine step, dose accounting, events.
5. `devctl(SET_TARGET)` with the pump rate so the simulated line flow follows the pump.
6. Watchdog thread confirms the cycle completed.

## Files
- `qnx/common/` shared core and protocol
- `qnx/flowsensor/`, `qnx/safedose_ctl/`, `qnx/safedose_sup/`, `qnx/safedose_gw/`, `qnx/tools/sd_cli.c`
- `bridge/` Node bridge (standard library only)
- `dashboard/` React + Vite + TypeScript
- `tests/unit/`, `tests/qnx/`, `tests/gw/`, `bridge/test/`
- `scripts/` build, deploy, run, tunnel
