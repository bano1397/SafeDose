#!/bin/bash
# Start the full SafeDose demo: QNX stack (in the QEMU guest), SSH tunnel, bridge, dashboard.
# Engineering simulation on QNX 8.0 (QEMU). Not a medical device.
# Ctrl-C stops the Mac-side processes (tunnel, bridge, dashboard). The QNX stack keeps running;
# stop it with scripts/stop_demo.sh --qnx or scripts/qnx_stack.sh stop.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
RUN="$ROOT/.run"
mkdir -p "$RUN"

"$HERE/stop_demo.sh" >/dev/null 2>&1   # clean up any earlier Mac-side run

echo "[1/4] starting QNX stack in the guest"
"$HERE/qnx_stack.sh" start-fresh || { echo "QNX stack failed to start (is the QEMU guest running?)"; exit 1; }

echo "[2/4] starting SSH tunnel 127.0.0.1:17100 -> guest:7100"
"$HERE/tunnel.sh" > "$RUN/tunnel.log" 2>&1 &
echo $! > "$RUN/tunnel.pid"
for _ in $(seq 1 20); do nc -z 127.0.0.1 17100 2>/dev/null && break; sleep 0.5; done

echo "[3/4] starting bridge on 127.0.0.1:8787"
node "$ROOT/bridge/server.mjs" > "$RUN/bridge.log" 2>&1 &
echo $! > "$RUN/bridge.pid"

echo "[4/4] starting dashboard on 127.0.0.1:5173"
[ -d "$ROOT/dashboard/node_modules" ] || (cd "$ROOT/dashboard" && npm install --no-fund --no-audit)
(cd "$ROOT/dashboard" && exec npx vite --host 127.0.0.1 --port 5173 --strictPort) > "$RUN/vite.log" 2>&1 &
echo $! > "$RUN/vite.pid"

cleanup() { echo; echo "stopping Mac-side processes"; "$HERE/stop_demo.sh"; exit 0; }
trap cleanup INT TERM

for _ in $(seq 1 30); do curl -s -m 1 http://127.0.0.1:5173/ >/dev/null 2>&1 && break; sleep 0.5; done
echo
echo "SafeDose dashboard: http://127.0.0.1:5173"
echo "Bridge log: $RUN/bridge.log   (Ctrl-C to stop)"
wait
