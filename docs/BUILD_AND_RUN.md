# Build and run

## Requirements (all free)
- QNX SDP 8.0 under the free non-commercial licence, installed in a Docker container named `qnx-build` (Ubuntu 22.04 amd64) with this repository's parent folder mounted at `/work`. Set-up scripts: `tools/qnx-docker/`; full steps in `docs/QNX_SETUP.md`.
- The QNX 8.0 x86_64 QEMU image built with the SDP's `mkqnximage`, started with `tools/run-qnx-x86_64.sh` (SSH forwarded to 127.0.0.1:2222, key in `../.ssh-qnx/` or set `QNX_SSH_KEY`).
- Node 18 or newer (tested with Node 24), npm, Python 3. Optional: Ollama with any local model, for the advisory analyst.

## Build
```bash
scripts/build.sh
```
This builds `flowsensor`, `safedose_ctl`, `safedose_sup`, `safedose_gw`, `sd_cli` and `unit_tests` into `build/qnx/` using `qcc -Vgcc_ntox86_64 -Wall -Wextra -Werror`.

## Deploy and run on QNX
```bash
scripts/qscp.sh build/qnx/*        # copy to /data/safedose on the guest
scripts/qnx_stack.sh start         # supervisor (starts sensor + controller) and gateway
scripts/qssh.sh '/data/safedose/sd_cli status'
```
Useful on the guest: `cat /dev/flow0`, `echo "fault stale" > /dev/flow0`, `sd_cli ack`, `sd_cli dose 50 5`, `slog2info -b safedose_ctl`.

## Dashboard
```bash
(cd dashboard && npm install)      # once
scripts/run_demo.sh                # QNX stack + SSH tunnel + bridge + dashboard
```
Open http://127.0.0.1:5173. Stop with Ctrl-C or `scripts/stop_demo.sh --qnx`.

## Tests
```bash
scripts/run_tests.sh
```
See `TESTING.md`.
