# Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `ssh: connect to host 127.0.0.1 port 2222: Connection refused` | QEMU guest not running | Start it: `vm/run-qnx-x86_64.sh` from the parent folder (keep that terminal open) and wait for the login prompt. |
| `Host key verification failed` | the guest's host key changed after a rebuild | The scripts already pass `-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null`; use `scripts/qssh.sh`, not plain `ssh`. |
| `flowsensor: /dev/flow0 already exists` | another flowsensor is running | `scripts/qnx_stack.sh stop`, then start again. |
| `sd_cli: error=cannot_connect name=safedose_ctl` | controller not running | `scripts/qnx_stack.sh start`; check `slog2info -b safedose_sup`. |
| Dashboard shows "gateway link down" | tunnel or gateway not running | Run `scripts/tunnel.sh` and `scripts/qnx_stack.sh start`. The token changes on every gateway start; the bridge reads it again on reconnect. |
| Port 8787 or 5173 in use on the Mac | another app | Set `PORT` for the bridge or change the Vite port; ports 7000 and 8080 were already busy on the development Mac, which is why 8787 and 17100 are used. |
| Controller stays in AWAITING_ACK | by design | Send the operator ACK (`sd_cli ack` or the dashboard button). |
| Sensor latched UNAVAILABLE | more than 3 failures in 60 s (SR-10) | `sd_cli reset-latch` or the dashboard button, after checking the cause. |
| `qcc: no license` inside Docker | licence is per container home | Always build with `scripts/build.sh`, which uses the `qnx-build` container where the licence is activated. Do not delete that container. |
| Build fails with stale coverage warnings on the Mac | old `.gcda` files | `rm -f build/host/*.gcda` and rebuild (the test script does this). |
