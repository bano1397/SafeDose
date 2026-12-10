#!/bin/sh
# SafeDose fault-injection and recovery tests. Runs ON the QNX target from /data/safedose.
# Asserts on controller state, reason and rule IDs only (no timing figures).
cd /data/safedose || exit 1
PASS=0; FAIL=0
CLI=./sd_cli

result() { # id PASS|FAIL text
  echo "RESULT $1 $2 $3"
  if [ "$2" = PASS ]; then PASS=$((PASS+1)); else FAIL=$((FAIL+1)); fi
}
field() { $CLI status 2>/dev/null | grep "^$1=" | head -1 | sed "s/^$1=//"; }
supf()  { $CLI sup 2>/dev/null | grep "^$1=" | head -1 | sed "s/^$1=//"; }
wait_state() { $CLI wait-state "$1" "$2" >/dev/null 2>&1; }
ev_has() { grep -c "$1" events.log 2>/dev/null; }
mark() { MARK=$(wc -l < events.log 2>/dev/null | tr -d ' '); }
ev_since() { tail -n +$((MARK+1)) events.log 2>/dev/null | grep -c "$1"; }

stop_stack() {
  slay -s TERM safedose_sup >/dev/null 2>&1; sleep 1
  slay -s KILL safedose_ctl flowsensor safedose_sup >/dev/null 2>&1; sleep 0.5
}
start_stack() {
  stop_stack
  rm -f events.log events.log.1 sensor_latched
  nohup ./safedose_sup > sup.out 2>&1 &
  sleep 2
}
to_ready() {
  wait_state AWAITING_ACK 20000 && $CLI ack >/dev/null && wait_state READY 2000
}

start_stack
# FI-01 normal start-up -> READY only after validation and ACK
S=$(field state)
$CLI dose 50 5 >/dev/null; R=$?
if [ "$R" = 3 ] && to_ready && $CLI dose 50 5 | grep -q ACCEPTED; then
  result FI-01 PASS "start ($S) rejects dose; after validation + ACK READY accepts dose"
else result FI-01 FAIL "start=$S dose_rc=$R state=$(field state)"; fi
sleep 1
P=$(field pump_rate_milli)
[ "$P" = 50000 ] && result FI-01b PASS "pump output 50.000 mL/h while infusing in READY" || result FI-01b FAIL "pump=$P"

# FI-02 stale sensor
mark; $CLI fault stale >/dev/null; sleep 0.5
$CLI dose 40 5 >/dev/null; R=$?
wait_state SAFE_HOLD 5000; S=$(field state); P=$(field pump_rate_milli)
if [ "$R" = 3 ] && [ "$S" = SAFE_HOLD ] && [ "$P" = 0 ] && [ "$(ev_since '"rule":1,')" -gt 0 ]; then
  result FI-02 PASS "stale data: dose rejected, SAFE_HOLD (SR-1), pump 0"
else result FI-02 FAIL "dose_rc=$R state=$S pump=$P"; fi
$CLI fault clear >/dev/null

# FI-03 out of range
to_ready; $CLI dose 50 5 >/dev/null; mark
$CLI fault range >/dev/null; wait_state SAFE_HOLD 3000; S=$(field state); P=$(field pump_rate_milli)
if [ "$S" = SAFE_HOLD ] && [ "$P" = 0 ] && [ "$(ev_since OUT_OF_RANGE)" -gt 0 ]; then
  result FI-03 PASS "out-of-range reading: SAFE_HOLD (SR-2), pump 0"
else result FI-03 FAIL "state=$S pump=$P"; fi
$CLI fault clear >/dev/null

# FI-04 corrupt samples
to_ready; mark; PID=$(field pid)
$CLI fault corrupt >/dev/null; wait_state SAFE_HOLD 3000; S=$(field state)
if [ "$S" = SAFE_HOLD ] && [ "$(ev_since CORRUPT_DATA)" -gt 0 ] && [ "$(field pid)" = "$PID" ]; then
  result FI-04 PASS "corrupt samples discarded, SAFE_HOLD (SR-4), controller still running"
else result FI-04 FAIL "state=$S"; fi
$CLI fault clear >/dev/null

# FI-05/06 sensor driver crash and automatic restart
to_ready; $CLI dose 50 5 >/dev/null; mark
$CLI kill-sensor >/dev/null; sleep 0.3
S=$(field state); P=$(field pump_rate_milli)
if [ "$S" = SAFE_HOLD ] && [ "$P" = 0 ] && [ "$(ev_since SENSOR_DOWN)" -gt 0 ]; then
  result FI-05 PASS "driver crash: SENSOR_DOWN, SAFE_HOLD (SR-8), pump 0"
else result FI-05 FAIL "state=$S pump=$P"; fi
sleep 2
SEEN_READY=0; for i in 1 2 3 4 5 6 7 8 9 10; do [ "$(field state)" = READY ] && SEEN_READY=1; sleep 0.5; done
wait_state AWAITING_ACK 15000; S=$(field state)
if [ "$SEEN_READY" = 0 ] && [ "$S" = AWAITING_ACK ] && [ "$(supf sensor_restarts)" -ge 1 ] && [ "$(ev_since RECOVERY_VALIDATION)" -gt 0 ]; then
  result FI-06 PASS "driver restarted by supervisor; RECOVERY -> VALIDATION -> AWAITING_ACK, never READY on its own (SR-11)"
else result FI-06 FAIL "seen_ready=$SEEN_READY state=$S restarts=$(supf sensor_restarts)"; fi

# FI-08 awaiting ACK still rejects dosing
$CLI dose 50 5 >/dev/null; R=$?
[ "$R" = 3 ] && result FI-08 PASS "AWAITING_ACK: dose rejected until operator ACK" || result FI-08 FAIL "dose_rc=$R"
# FI-09 ACK -> READY
$CLI ack >/dev/null; wait_state READY 2000 && result FI-09 PASS "operator ACK -> READY" || result FI-09 FAIL "state=$(field state)"

# FI-07 fault during validation resets validation
$CLI kill-sensor >/dev/null; wait_state RECOVERY_VALIDATION 10000; sleep 1
V1=$(field valid_run | cut -d/ -f1); mark
$CLI fault range >/dev/null; wait_state SAFE_HOLD 3000; S=$(field state)
$CLI fault clear >/dev/null; sleep 0.3; V2=$(field valid_run | cut -d/ -f1)
if [ "$S" = SAFE_HOLD ] && [ "$(ev_since VALIDATION_FAILED)" -gt 0 ] && [ "${V1:-0}" -ge 5 ] && [ "${V2:-99}" -lt "$V1" ]; then
  result FI-07 PASS "fault during validation: SAFE_HOLD, validation restarts from zero (v1=$V1 v2=$V2)"
else result FI-07 FAIL "state=$S v1=$V1 v2=$V2"; fi

# FI-14 redundant channel disagreement (SR-16)
to_ready; $CLI dose 50 5 >/dev/null; mark
$CLI fault disagree >/dev/null; wait_state SAFE_HOLD 3000; S=$(field state); P=$(field pump_rate_milli)
if [ "$S" = SAFE_HOLD ] && [ "$P" = 0 ] && [ "$(ev_since SENSOR_DISAGREE)" -gt 0 ]; then
  result FI-14 PASS "channel A/B disagreement: SAFE_HOLD (SR-16), pump 0"
else result FI-14 FAIL "state=$S pump=$P"; fi
$CLI fault clear >/dev/null

# FI-15 occlusion flag (SR-5)
to_ready; $CLI dose 50 5 >/dev/null; mark
$CLI fault flag >/dev/null; sleep 1.5; S=$(field state); P=$(field pump_rate_milli)
if [ "$S" != READY ] && [ "$P" = 0 ] && [ "$(ev_since SENSOR_FLAG)" -gt 0 ]; then
  result FI-15 PASS "occlusion flag: pump stopped, state $S (SR-5)"
else result FI-15 FAIL "state=$S pump=$P"; fi
$CLI fault clear >/dev/null

# FI-16 implausible spikes (SR-3)
to_ready; $CLI dose 50 5 >/dev/null; mark
$CLI fault spike >/dev/null; wait_state SAFE_HOLD 4000; S=$(field state); P=$(field pump_rate_milli)
if [ "$S" = SAFE_HOLD ] && [ "$P" = 0 ] && [ "$(ev_since IMPLAUSIBLE_CHANGE)" -gt 0 ]; then
  result FI-16 PASS "repeated implausible changes: SAFE_HOLD (SR-3)"
else result FI-16 FAIL "state=$S pump=$P"; fi
$CLI fault clear >/dev/null

# FI-12 hung driver (communication loss): devctl timeout, supervisor PING detects and kills
to_ready; $CLI dose 50 5 >/dev/null; mark; H0=$(supf hang_detections)
$CLI fault hang >/dev/null; wait_state SAFE_HOLD 5000; S=$(field state); P=$(field pump_rate_milli)
sleep 3; H1=$(supf hang_detections)
if [ "$S" = SAFE_HOLD ] && [ "$P" = 0 ] && [ "$H1" -gt "$H0" ] && [ "$(ev_since SENSOR_IO)$(ev_since SENSOR_DOWN)" != 00 ]; then
  result FI-12 PASS "hung driver: I/O timeout -> SAFE_HOLD (SR-8); supervisor detected hang and restarted driver"
else result FI-12 FAIL "state=$S pump=$P hangs=$H0->$H1"; fi

# FI-18 a second DOSE_START while infusing is refused (review fix: VTBI bypass)
to_ready; $CLI dose 50 5 >/dev/null; R=$($CLI dose 50 5 | grep reason=)
[ "$R" = "reason=ALREADY_INFUSING" ] && result FI-18 PASS "second dose request while infusing refused (ALREADY_INFUSING)" || result FI-18 FAIL "$R"
$CLI stop >/dev/null

# FI-11 controller crash -> restarts in SAFE_HOLD, never READY (SR-12)
to_ready; $CLI dose 50 5 >/dev/null
sleep 0.5; T0=$(cat /dev/flow0 | sed 's/.*target=//')
$CLI kill-ctl >/dev/null; sleep 0.6
T=$(cat /dev/flow0 | sed 's/.*target=//')
[ "$T0" = "50.000" ] && [ "$T" = "0.000" ] && result FI-11b PASS "controller killed while infusing: sensor-side pump target lease expired, target 0" || result FI-11b FAIL "target before=$T0 after=$T"
sleep 1.9
S=$(field state); C=$(supf ctl_restarts); P=$(field pump_rate_milli)
if [ "$C" -ge 1 ] && [ "$S" != READY ] && [ "$P" = 0 ]; then
  result FI-11 PASS "controller crash: supervisor restarted it, starts in $S, pump 0 (SR-12)"
else result FI-11 FAIL "state=$S ctl_restarts=$C pump=$P"; fi

# FI-10 restart storm -> bounded restarts and latch (SR-10)
start_stack; wait_state RECOVERY_VALIDATION 10000
for i in 1 2 3 4 5; do $CLI kill-sensor >/dev/null 2>&1; sleep 1.2; done
sleep 9
L=$(supf latched); RS=$(supf sensor_restarts); S=$(field state)
$CLI dose 50 5 >/dev/null; R=$?
if [ "$L" = 1 ] && [ "${RS:-0}" -ge 1 ] && [ "$RS" -le 3 ] && [ "$S" = SAFE_HOLD ] && [ "$R" = 3 ] && [ "$(ev_has SENSOR_UNAVAILABLE)" -gt 0 ]; then
  result FI-10 PASS "5 crashes: $RS restarts, then latched UNAVAILABLE (SR-10); dosing refused"
else result FI-10 FAIL "latched=$L restarts=$RS state=$S dose_rc=$R"; fi
# FI-22 a pulse from a process that is not the supervisor is ignored (LATCH_CLEARED spoof)
$CLI pulse 5 >/dev/null; sleep 0.3
[ "$(field latched)" = 1 ] && [ "$(field state)" = SAFE_HOLD ] && result FI-22 PASS "spoofed LATCH_CLEARED pulse from sd_cli ignored; latch kept" || result FI-22 FAIL "latched=$(field latched) state=$(field state)"

# FI-19 latch survives a supervisor restart (all three processes killed and the supervisor started again)
slay -s KILL safedose_sup safedose_ctl flowsensor >/dev/null 2>&1; sleep 0.5
nohup ./safedose_sup > sup.out 2>&1 &
sleep 2.5
L=$(supf latched); SA=$(supf sensor_alive); S=$(field state); CL=$(field latched)
$CLI dose 50 5 >/dev/null; R=$?
if [ "$L" = 1 ] && [ "$SA" = 0 ] && [ "$CL" = 1 ] && [ "$S" = SAFE_HOLD ] && [ "$R" = 3 ] && [ -f sensor_latched ]; then
  result FI-19 PASS "supervisor restarted: SENSOR_UNAVAILABLE latch restored from file, sensor not started, dosing refused (SR-10)"
else result FI-19 FAIL "sup_latched=$L sensor_alive=$SA ctl_latched=$CL state=$S dose_rc=$R"; fi
# FI-10b operator reset of latch -> validation again, not READY
$CLI reset-latch >/dev/null; wait_state RECOVERY_VALIDATION 10000 && [ "$(supf latched)" = 0 ] \
  && result FI-10b PASS "operator latch reset: sensor restarted, validation runs again" \
  || result FI-10b FAIL "state=$(field state) latched=$(supf latched)"

# FI-21 pump-target lease also holds while the sensor is frozen (stale) and the controller dies
start_stack; to_ready; $CLI dose 50 5 >/dev/null; sleep 0.5
$CLI fault stale >/dev/null; $CLI kill-ctl >/dev/null; sleep 0.7
T=$(cat /dev/flow0 | sed 's/.*target=//')
[ "$T" = "0.000" ] && result FI-21 PASS "stale fault + controller crash: sensor-side pump target fell to 0" || result FI-21 FAIL "target=$T"
$CLI fault clear >/dev/null 2>&1

# FI-20 supervisor crash: orphaned controller and sensor stop and exit; a new supervisor starts cleanly
start_stack; to_ready; $CLI dose 50 5 >/dev/null; sleep 0.3
slay -s KILL safedose_sup >/dev/null 2>&1; sleep 1.5
LEFT=$(pidin -f an | grep -cE "safedose_ctl|flowsensor")
nohup ./safedose_sup > sup.out 2>&1 &
sleep 2; wait_state RECOVERY_VALIDATION 10000; S=$(field state)
if [ "$LEFT" = 0 ] && [ "$S" = RECOVERY_VALIDATION ] && [ "$(ev_has 'supervisor')$(ev_has SENSOR_UNAVAILABLE)" != 00 ]; then
  result FI-20 PASS "supervisor killed: orphaned controller stopped the pump and exited, sensor exited; new supervisor recovered to validation"
else result FI-20 FAIL "left=$LEFT state=$S"; fi

# FI-17 malformed write to the driver is refused
echo "fault nonsense" > /dev/flow0 2>/dev/null; R1=$?
head -c 300 /dev/zero | tr '\0' 'a' > /dev/flow0 2>/dev/null; R2=$?
[ "$R1" != 0 ] && [ "$R2" != 0 ] && result FI-17 PASS "driver rejects unknown fault name and over-long write" || result FI-17 FAIL "r1=$R1 r2=$R2"

# FI-23 a non-root process cannot start a dose, acknowledge or kill the sensor (SR-19); stop stays open
to_ready
R1=$(on -u user2 $CLI dose 50 5 | grep reason=); S1=$(field state); P1=$(field pump_rate_milli)
R2=$(on -u user2 $CLI kill-sensor | grep reason=); A2=$(supf sensor_alive)
R3=$($CLI dose 50 5 | grep reason=)
R4=$(on -u user2 $CLI stop | grep reason=); P4=$(field pump_rate_milli)
R5=$(on -u user2 $CLI ack | grep reason=)
if [ "$R1" = "reason=NOT_AUTHORIZED" ] && [ "$S1" = READY ] && [ "$P1" = 0 ] && [ "$R2" = "reason=NOT_AUTHORIZED" ] && [ "$A2" = 1 ] \
   && [ "$R3" = "reason=OK" ] && [ "$R4" = "reason=OK" ] && [ "$P4" = 0 ] && [ "$R5" = "reason=NOT_AUTHORIZED" ]; then
  result FI-23 PASS "non-root dose, ACK and kill-sensor refused (NOT_AUTHORIZED); root dose accepted; non-root stop allowed"
else result FI-23 FAIL "dose=$R1 state=$S1 pump=$P1 kill=$R2 alive=$A2 rootdose=$R3 stop=$R4 pump=$P4 ack=$R5"; fi

if [ -x ./safedose_gw ] && [ -f fi_gw.sh ]; then . ./fi_gw.sh; fi

stop_stack
echo "SUMMARY total=$((PASS+FAIL)) pass=$PASS fail=$FAIL"
