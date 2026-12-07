#!/bin/bash
# Start or stop the SafeDose stack on the QNX guest. Usage: scripts/qnx_stack.sh start|stop|status
cd "$(dirname "$0")"
case "${1:-status}" in
  start|start-fresh)
         # "start" keeps a SENSOR_UNAVAILABLE latch from an earlier run (SR-10); "start-fresh" clears it and the log.
         CLR=""; [ "$1" = start-fresh ] && CLR="rm -f events.log events.log.1 sensor_latched;"
         ./qssh.sh "cd /data/safedose; slay -s KILL safedose_gw safedose_sup safedose_ctl flowsensor >/dev/null 2>&1; sleep 0.5; $CLR"' nohup ./safedose_sup > sup.out 2>&1 & sleep 1.5; nohup ./safedose_gw > gw.out 2>&1 & sleep 0.5; pidin -f an | grep -E "safedose|flowsensor"' </dev/null ;;
  stop)  ./qssh.sh 'slay -s TERM safedose_gw safedose_sup >/dev/null 2>&1; sleep 1; slay -s KILL safedose_gw safedose_sup safedose_ctl flowsensor >/dev/null 2>&1; echo stopped' </dev/null ;;
  status) ./qssh.sh 'cd /data/safedose; pidin -f an | grep -E "safedose|flowsensor"; ./sd_cli status | head -3' </dev/null ;;
esac
