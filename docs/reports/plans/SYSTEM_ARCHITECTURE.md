> Planning document written before implementation (7 Dec 2026). Some paths and names changed during the build; the README and `docs/` describe the final system.

# SafeDose system architecture

> Planning document written before implementation. Some names and paths changed during the build; the docs in `docs/` describe the final code.

## Component dependency diagram
```
 QNX 8.0 guest (QEMU x86_64)                                            Mac host (Apple Silicon)
 ┌─────────────────────────────────────────────────────────────┐
 │  safedose_sup  (fault supervisor, parent process)           │
 │    │ posix_spawn / waitpid        │ pulses SENSOR_DOWN/UP   │
 │    ▼                              ▼                         │
 │  flowsensor ──/dev/flow0──►  safedose_ctl  (safety ctrl)    │
 │  (resource mgr)  devctl/read   name "safedose_ctl"          │
 │   ▲ write "fault …"             ▲ MsgSend (cmds/status)     │
 │   │                             │                           │
 │  safedose_gw  (gateway: TCP :7100, token, JSON lines) ──────┼──► QEMU hostfwd 127.0.0.1:7100
 └─────────────────────────────────────────────────────────────┘          │
                                                                          ▼
                                                     bridge (Node, 127.0.0.1:8787, SSE)
                                                                          │
                                                                          ▼
                                                     Safety Command Center (React/TS, browser)
```
- **Fallback link:** if the hostfwd on 7100 fails, the bridge reaches the gateway through `ssh -L 7100:127.0.0.1:7100` over the existing port 2222.

## Processes
| Process | QNX technologies | Role |
|---|---|---|
| `flowsensor` | resource manager (`resmgr_attach`, `iofunc_*`), `devctl`, timer pulse | The simulated sensor at `/dev/flow0`. It owns fault injection and the health PING. |
| `safedose_ctl` | `name_attach` channel, `MsgReceive`/`MsgReply`, pulses (timer, supervisor, `_PULSE_CODE_DISCONNECT`), SCHED_FIFO loop thread, PRIO_INHERIT mutex | The validation, state machine, simulated pump output and event log. |
| `safedose_sup` | `posix_spawn`, `waitpid`, `MsgSendPulse`, `name_open` | Starts and supervises the sensor and the controller, applies the restart policy, accepts operator supervision commands. |
| `safedose_gw` | BSD sockets (io-sock), `name_open`/`MsgSend`, file I/O to `/dev/flow0` | The only network-facing piece. It maps an allow-list of commands to IPC, and the safety path never depends on it. |

## Message protocol (`qnx/common/sd_protocol.h`)
- **Sample:** `sd_sample_t {u16 version; u16 size; u32 seq; u64 t_ms; i32 flow_milli_mlh; u32 flags; u16 crc16;}`. Flow is stored in fixed point (mL/h × 1000), so no floats go over IPC.
- **Message types:** `SD_MSG_BASE = _IO_MAX + 1`, then DOSE_START{rate, vtbi}, DOSE_STOP, OP_ACK, OP_RESET, GET_STATUS, GET_EVENTS{since_id}, SUP_KILL_SENSOR, SUP_RESTART_SENSOR, SUP_RESET_LATCH.
- **Every reply:** `{i32 result; i32 reason_code; …}`. The reason codes form an enum, mapped to text in a single table.
- **Pulse codes:** `SD_PULSE_TICK`, `SD_PULSE_SENSOR_DOWN`, `SD_PULSE_SENSOR_UP` (between `_PULSE_CODE_MINAVAIL` and `_PULSE_CODE_MAXAVAIL`).
- **devctl:** `DCMD_SD_GET_SAMPLE` (`__DIOF`), `DCMD_SD_INJECT` (`__DIOT`), `DCMD_SD_PING` (`__DION`).

## Safety state transition diagram
```
              start
                │
          ┌─────▼──────┐  init ok (always)
          │INITIALIZING├────────────────────────┐
          └────────────┘                        ▼
                                          ┌───────────┐◄────── any critical fault (SR-2,4,5,8)
  OP_ACK when sensor valid ──────────────►│ SAFE_HOLD │◄────── stale > 1 s, 3 spikes/2 s
  (first boot path: SAFE_HOLD→VALIDATION) └─────┬─────┘
                                                │ sensor service up (SENSOR_UP / first valid)
                                         ┌──────▼──────────┐
                                         │RECOVERY_PENDING │
                                         └──────┬──────────┘ first valid sample
                                         ┌──────▼─────────────┐ invalid sample → SAFE_HOLD
                                         │RECOVERY_VALIDATION │ (count resets)
                                         └──────┬─────────────┘
                                                │ 50 consecutive valid samples
                                         ┌──────▼──────┐  invalid → SAFE_HOLD
                                         │AWAITING_ACK │
                                         └──────┬──────┘
                                                │ OPERATOR_ACK (explicit)
                                         ┌──────▼──┐  1 stale/spike  ┌─────────┐
                                         │  READY  ├────────────────►│ WARNING │
                                         │(dosing  │◄────────────────┤(no new  │
                                         │ allowed)│  N clean samples│ doses)  │
                                         └────┬────┘                 └────┬────┘
                                              │ critical fault             │ escalation
                                              └────────► SAFE_HOLD ◄───────┘
   Any state ── shutdown cmd / SIGTERM ──► SHUTDOWN (pump 0, log flushed)
```
- **First boot follows the recovery path** (SAFE_HOLD, RECOVERY_PENDING, VALIDATION, AWAITING_ACK, then ACK to READY). Every start therefore needs proven data and an operator.
- **The state module is pure:** `sd_next_state(state, event, ctx) -> (state', actions[])`. It has no I/O, so it can be unit-tested exhaustively on the host and on QNX.

## Data flow per 100 ms control cycle
1. A timer pulse arrives.
2. The controller calls `devctl(fd, DCMD_SD_GET_SAMPLE)`, with a timeout through `TimerTimeout`.
3. `sd_validate()` returns OK, STALE, RANGE, SPIKE, CORRUPT, FLAG or IO_ERROR.
4. `sd_next_state()` runs.
5. The actions are applied: pump rate, alert, event entry.
6. Status is published for GET_STATUS.

## Event record
`{id, t_ms, type, state_from, state_to, rule_id, reason_code, sample_seq, flow, detail[64]}`
- Kept in a ring buffer of 512 entries.
- Also appended as one JSON line per event to `/tmp/safedose/events.log`, which is created at runtime.
- The dashboard replay is built **only** from these records.

## Mac side
- **Bridge** (`dashboard/local_bridge`):
  - Node 24, standard library only (`net`, `http`). No npm dependencies.
  - Keeps one TCP connection to the gateway.
  - Re-publishes status and events over SSE at `/api/stream`.
  - Accepts `POST /api/cmd` for allow-listed commands only.
  - Binds to 127.0.0.1.
  - Gets the token by reading `/tmp/safedose/token` over SSH at startup.
- **Frontend** (`dashboard/frontend`): Vite, React and TypeScript, with plain CSS variables and no UI kit.
  - The dark navy theme with a teal accent.
  - The sections listed in FR-D4.
  - It shows OFFLINE whenever the SSE stream is not live.

## Proposed directory structure
```
SafeDose/
  README.md  LICENSE (Apache-2.0)  .gitignore
  docs/      requirements, safety, architecture, build_and_run, testing, limitations, qnx_technology_mapping
  research/  plans/
  qnx/
    common/        sd_protocol.h sd_validate.[ch] sd_state.[ch] sd_events.[ch] sd_crc16.[ch]
    flowsensor/    main.c sim.c Makefile
    safedose_ctl/  main.c Makefile
    safedose_sup/  main.c Makefile
    safedose_gw/   main.c Makefile
    Makefile       (builds all; output → build/x86_64/)
  tests/
    unit/          test_validate.c test_state.c (host + QNX)
    qnx/           rm_tests.sh fi_tests.sh (run ON QNX via ssh), expected results
    tools/         sd_cli.c (QNX test client: send cmds, read status)
  dashboard/  local_bridge/  frontend/
  scripts/    build.sh deploy_to_qnx.sh boot_qnx.sh run_tests.sh run_demo.sh
  artifacts/test_reports/   (generated, committed: real reports only)
  demo/       demo_script.md video_storyboard.md
  submission/ DEVPOST_DESCRIPTION.md TECHNICAL_OVERVIEW.md JUDGING_EVIDENCE.md FINAL_CHECKLIST.md
```
