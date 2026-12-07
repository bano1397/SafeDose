#!/bin/bash
# Runs the video's demo sequence through the real bridge -> gateway -> QNX path and asserts
# each state the controller reports. Requires scripts/run_demo.sh to be running.
B=http://127.0.0.1:8787; PASS=0; FAIL=0
cmd(){ curl -s -X POST $B/api/cmd -H 'Content-Type: application/json' -H 'Origin: http://127.0.0.1:5173' -d "$1"; }
st(){ curl -s $B/api/state | python3 -c "import json,sys;d=json.load(sys.stdin);s=d.get('status') or {};print(s.get('state'),s.get('pump_rate_milli'),(s.get('sup') or {}).get('latched'),d['link']['state'])"; }
waitst(){ for i in $(seq 1 $(( $2 * 5 ))); do [ "$(st | cut -d' ' -f1)" = "$1" ] && return 0; sleep 0.2; done; return 1; }
chk(){ if eval "$2"; then echo "RESULT $1 PASS $3"; PASS=$((PASS+1)); else echo "RESULT $1 FAIL $3 (now: $(st))"; FAIL=$((FAIL+1)); fi; }
chk D-01 '[ "$(st | cut -d" " -f4)" = up ]' "bridge authenticated to the QNX gateway (protocol 2)"
chk D-02 'waitst AWAITING_ACK 25' "controller validated the sensor and waits for the operator"
chk D-03 'cmd "{\"cmd\":\"dose_start\",\"rate\":50,\"vtbi\":5}" | grep -q NOT_READY' "dose before ACK rejected NOT_READY"
chk D-04 'cmd "{\"cmd\":\"ack\"}" | grep -q ACCEPTED && waitst READY 3' "operator ACK -> READY"
chk D-05 'cmd "{\"cmd\":\"dose_start\",\"rate\":50,\"vtbi\":5}" | grep -q ACCEPTED && sleep 1 && [ "$(st | cut -d" " -f2)" = 50000 ]' "dose accepted, pump 50 mL/h"
chk D-06 'cmd "{\"cmd\":\"kill_sensor\"}" | grep -q ACCEPTED && waitst SAFE_HOLD 2 && [ "$(st | cut -d" " -f2)" = 0 ]' "sensor driver killed -> SAFE_HOLD, pump 0"
chk D-07 'waitst AWAITING_ACK 25' "driver restarted and re-validated; stops at AWAITING_ACK, not READY"
cmd '{"cmd":"ack"}' >/dev/null; waitst READY 3; cmd '{"cmd":"dose_start","rate":50,"vtbi":5}' >/dev/null
chk D-08 'cmd "{\"cmd\":\"fault\",\"name\":\"disagree\"}" | grep -q ACCEPTED && waitst SAFE_HOLD 3' "channel disagreement -> SAFE_HOLD (SR-16)"
cmd '{"cmd":"fault","name":"none"}' >/dev/null
chk D-09 'waitst AWAITING_ACK 25 && cmd "{\"cmd\":\"ack\"}" | grep -q ACCEPTED && waitst READY 3' "recovered and acknowledged"
cmd '{"cmd":"dose_start","rate":50,"vtbi":5}' >/dev/null
chk D-10 'cmd "{\"cmd\":\"fault\",\"name\":\"hang\"}" | grep -q ACCEPTED && waitst SAFE_HOLD 3 && [ "$(st | cut -d" " -f2)" = 0 ]' "hung driver -> watchdog SAFE_HOLD, pump 0"
chk D-11 'waitst AWAITING_ACK 30' "supervisor killed the hung driver; recovery back to AWAITING_ACK"
chk D-12 'curl -s "$B/api/events?since=0" | grep -q SENSOR_DISAGREE' "audit trail holds the SR-16 event"
echo "SUMMARY total=$((PASS+FAIL)) pass=$PASS fail=$FAIL"
