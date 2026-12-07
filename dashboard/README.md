# SafeDose dashboard

Vite + React + TypeScript. Charts are plain SVG. Engineering simulation on QNX 8.0 (QEMU). Not a medical device.

```
npm install
npm run dev     # http://127.0.0.1:5173, proxies /api to the bridge on 127.0.0.1:8787
npm run build   # tsc --noEmit + vite build into dist/ (served by the bridge at http://127.0.0.1:8787)
```

Views: Overview, Live Monitoring (60 s flow chart, validation progress, rejected samples), Safety Controls
(start / stop / operator ACK with the gateway reply), Fault Injection Lab (simulation), Recovery Timeline,
Incident Replay (recorded sessions), Audit Log (filter, JSON/CSV export, optional local advisory analyst).

All values come from the bridge (live gateway data or recorded files). When the bridge or gateway link is down,
or the last status is older than 2 s, a banner is shown and the data is greyed out as not live.
For the whole demo use `scripts/run_demo.sh` from the project root.
