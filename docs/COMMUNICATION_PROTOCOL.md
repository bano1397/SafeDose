# Communication protocol

All definitions: `qnx/common/sd_ipc.h` and `qnx/common/sd_types.h`.

## 1. Sensor device `/dev/flow0` (resource manager)
| Operation | Format | Notes |
|---|---|---|
| `devctl(DCMD_SD_GET_SAMPLE)` | returns `sd_sample_t` (32 bytes) | version, size, seq, t_ms (CLOCK_MONOTONIC), flow A, flow B (mL/h x1000), flags, CRC-16/CCITT-FALSE, reserved |
| `devctl(DCMD_SD_SET_FAULT, int32)` | fault id 0..7 | simulation only |
| `devctl(DCMD_SD_PING)` | no data | supervisor liveness check |
| `devctl(DCMD_SD_SET_TARGET, int32)` | mL/h x1000 | simulated line flow follows the pump |
| `read()` | one text line | `seq=.. t_ms=.. flow_a=.. flow_b=.. flags=.. fault=.. target=..` |
| `write()` | `fault <name>`, `clear`, `target <mL/h>` | max 128 bytes (`E2BIG`), unknown text gives `EINVAL` |

Fault names: `none stale range spike corrupt flag disagree hang`.

## 2. Controller and supervisor messages (QNX MsgSend)
Request `sd_req_t {u16 type, u16 version=1, i32 a, i32 b, u32 since}`. Types start at `_IO_MAX + 0x101`.

| Message | Server | a / b | Reply |
|---|---|---|---|
| DOSE_START | safedose_ctl | rate mL/h x1000 / VTBI mL x1000 | `sd_reply_t {result, reason}` |
| DOSE_STOP, OP_ACK | safedose_ctl | none | `sd_reply_t` |
| GET_STATUS | safedose_ctl | none | `sd_status_t` |
| GET_EVENTS | safedose_ctl | since = last id seen | `sd_events_reply_t` (up to 16 events) |
| SUP_GET_STATUS | safedose_sup | none | `sd_sup_status_t` |
| SUP_KILL_SENSOR, SUP_KILL_CTL | safedose_sup | none (simulation) | `sd_reply_t` |
| SUP_RESET_LATCH | safedose_sup | none | `sd_reply_t` |

Requests shorter than `sd_req_t`, with a wrong version or an unknown type, get `MsgError(EINVAL)`; non-SafeDose I/O messages get `ENOSYS`.

## 3. Pulses (supervisor to controller)
`SD_PULSE_SENSOR_DOWN 2`, `SENSOR_UP 3`, `SENSOR_UNAVAILABLE 4`, `LATCH_CLEARED 5`. Code 1 is the private timer tick.

## 4. Gateway TCP protocol (port 7100 on the guest)
Newline-delimited JSON, one object per line, max 512 bytes per line from the client.
The gateway listens on 127.0.0.1:7100 inside the guest; the Mac reaches it only through `scripts/tunnel.sh` (SSH).
1. Gateway sends `{"type":"challenge","proto":2,"nonce":Ng}` (16 random bytes, hex, fresh for each connection).
2. Client sends `{"auth":HMAC-SHA256(token,"client:"+Ng),"nonce":Nc}` within 5 s. The token is created at gateway start in `/data/safedose/token` (mode 0600) and is used only as the HMAC key; it never crosses the network.
3. Gateway replies `{"type":"hello","proto":2,"proof":HMAC-SHA256(token,"server:"+Nc),...}`, then the controller's event history. The bridge checks the proof with a constant-time compare and relays nothing from a peer that has not proved itself.
There is no session key: after the handshake the lines are not individually authenticated (see `KNOWN_LIMITATIONS.md` item 10).
4. Every 200 ms: `{"type":"status",...}` (controller + supervisor fields) and any new `{"type":"event","event":{...}}`.
5. Commands (allow-list): `status`, `dose_start` (rate, vtbi), `dose_stop`, `ack`, `fault` (name), `kill_sensor`, `kill_ctl`, `reset_latch`. Reply: `{"type":"reply","cmd":..,"result":"ACCEPTED|REJECTED","reason":..}`.
6. Unknown command, bad auth, no auth in 5 s or an over-long line closes the connection.

The gateway has no authority of its own: every command becomes a QNX message to the controller or supervisor, which apply the safety rules.

## 5. Mac bridge (HTTP, 127.0.0.1:8787)
See `bridge/README.md`: Server-Sent Events relay at `/api/stream`, commands at `POST /api/cmd` (allow-list, range checks, same-origin check), recordings for incident replay.
