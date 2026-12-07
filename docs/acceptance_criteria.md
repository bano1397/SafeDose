# Acceptance criteria

Every criterion is verified **on QNX 8.0 in QEMU** unless it says "host". Each criterion has a test ID.

| AC | Covers | Criterion | Test |
|---|---|---|---|
| AC-1 | FR-A1/A2 | After `flowsensor` starts, `ls -l /dev/flow0` shows a character device and `cat /dev/flow0` prints a valid sample line | RM-01, RM-02 |
| AC-2 | FR-A3 | devctl returns an `sd_sample_t` with a valid CRC, and seq increases across calls | RM-03 |
| AC-3 | FR-A5/A6 | Each fault command changes the output as specified. Unknown commands give EINVAL, and a 200-byte write gives E2BIG | RM-04..RM-07 |
| AC-4 | FR-A7 | Two concurrent readers both get samples | RM-08 |
| AC-5 | SR-1..SR-5 | Host and QNX unit tests: every validation rule has passing and failing cases, with 100% branch coverage of `sd_validate.c` measured on the host with gcov | UT-* |
| AC-6 | FR-B1, SR-0 | Unit test: no state other than READY accepts DOSE_START. A table-driven test runs every state against every event | UT-STATE-* |
| AC-7 | Test 1 | Valid samples plus OPERATOR_ACK after start lead to READY, and DOSE_START is accepted | FI-01 |
| AC-8 | Test 2 | `fault stale` leads to DOSE_START being rejected with STALE_DATA, and to SAFE_HOLD after 1 s | FI-02 |
| AC-9 | Test 3 | `fault range` leads to SAFE_HOLD within 1 control cycle, with the pump output at 0 | FI-03 |
| AC-10 | Test 4 | `fault corrupt` causes samples to be discarded and counted; 3 in a row lead to SAFE_HOLD. The process does not crash | FI-04 |
| AC-11 | Test 5 | `slay flowsensor` leads to the SENSOR_DOWN event and SAFE_HOLD, and the supervisor logs the detection | FI-05 |
| AC-12 | Test 6 | The supervisor restarts the sensor, giving RECOVERY_PENDING and then RECOVERY_VALIDATION. It is never READY | FI-06 |
| AC-13 | Test 7 | An invalid sample during validation sends the controller back to SAFE_HOLD and resets the validation count | FI-07 |
| AC-14 | Test 8/9 | 50 valid samples lead to AWAITING_ACK. DOSE_START is still rejected. OPERATOR_ACK leads to READY | FI-08, FI-09 |
| AC-15 | Test 10 | 5 kills in 60 s give no more than 3 restarts, then the SENSOR_UNAVAILABLE latch. The state stays SAFE_HOLD and there is no restart loop | FI-10 |
| AC-16 | Test 11 | `slay safedose_ctl` makes the supervisor restart it, and it comes back in SAFE_HOLD, not READY | FI-11 |
| AC-17 | Test 12 | `fault hang` (the sensor stops replying) leads the controller to detect a devctl timeout and enter SAFE_HOLD. Killing the gateway changes no safety state | FI-12, FI-13 |
| AC-18 | FR-D2 | A command without a valid token is rejected and logged | SEC-01 |
| AC-19 | FR-D5 | When the bridge is stopped or the VM is down, the dashboard shows OFFLINE within 3 s and recovers when the link returns | DB-03 |
| AC-20 | FR-D6 | The replay of a real FI-02..FI-09 run lists events 1 to 8, and each one shows its cause, data, rule ID and state | DB-05 |
| AC-21 | NFR-4 | Clean clone, then `scripts/build.sh`, `deploy`, `run_tests`: everything passes with no manual steps | CB-01 |
