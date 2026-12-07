# SafeDose bridge

Local Node 24 bridge between the browser dashboard and the QNX gateway `safedose_gw`.
Standard library only, no npm dependencies. Engineering simulation on QNX 8.0 (QEMU). Not a medical device.

## Run

```
scripts/tunnel.sh &          # Mac 127.0.0.1:17100 -> guest gateway 7100
node bridge/server.mjs       # http://127.0.0.1:8787
```

Environment: `SD_GW_HOST` / `SD_GW_PORT` (default 127.0.0.1:17100), `SD_GW_TOKEN` (otherwise read on every
reconnect with `scripts/qssh.sh 'cat /data/safedose/token'`), `SD_BRIDGE_PORT` (default 8787).
The token is never logged, recorded, sent to the browser or sent over the network: the bridge and the gateway prove knowledge of it to each other with HMAC-SHA256 over fresh nonces (protocol 2, see docs/COMMUNICATION_PROTOCOL.md).

## API

| Method | Path | Notes |
|---|---|---|
| GET | `/api/stream` | Server-Sent Events: `snapshot`, then `status`, `event`, `reply`, `link` messages |
| GET | `/api/state` | link, latest status, status age, last 500 events, active recording |
| GET | `/api/events?since=N` | events with id > N |
| POST | `/api/cmd` | allow-listed commands only (`status`, `dose_start`, `dose_stop`, `ack`, `fault`, `kill_sensor`, `kill_ctl`, `reset_latch`); rate 0.1-500, vtbi 0.1-1000, fault name allow-list; returns the gateway reply |
| GET | `/api/recordings`, `/api/recordings/<name>` | JSONL session recordings in `artifacts/recordings/` |
| GET/POST | `/api/analyst` | optional local Ollama incident summary (advisory only, no path to `/api/cmd`) |

Security: listens on 127.0.0.1 only; `Host` header must be loopback; POSTs need `Content-Type: application/json`
and an `Origin` of `http://127.0.0.1:5173`, `http://localhost:5173` or the bridge itself; body max 1 KB;
recording names must match `session-YYYYMMDDTHHMMSSZ[-n].jsonl`.
Serves `dashboard/dist` at `/` when it has been built.

## Test

```
cd bridge && node --test
```
Covers the allow-list, validation, CSRF origin check, body size limit, recording-name traversal, and a fake
gateway (protocol 2 handshake, relay, history de-duplication, reconnect, wrong token), an impostor gateway that cannot prove the token (never shown as up, nothing relayed), and a silent peer (handshake timeout).
