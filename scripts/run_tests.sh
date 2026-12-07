#!/bin/bash
# Full SafeDose regression: host unit tests, QNX build, deploy, QNX unit + fault-injection,
# gateway/security tests over the SSH tunnel, bridge tests. Reports go to artifacts/test_reports/.
set -u
cd "$(dirname "$0")/.."
R=artifacts/test_reports; mkdir -p $R build/host
echo "== host unit tests"
rm -f build/host/*.gcda
cc -std=c99 -Wall -Wextra -Werror -O1 -g -o build/host/unit_tests tests/unit/test_main.c qnx/common/sd_crc16.c qnx/common/sd_names.c qnx/common/sd_state.c qnx/common/sd_validate.c qnx/common/sd_events.c qnx/common/sd_policy.c qnx/common/sd_sha256.c \
  && build/host/unit_tests > $R/unit_host_run.txt; tail -1 $R/unit_host_run.txt
echo "== QNX clean build"; rm -rf build/qnx; scripts/build.sh > $R/qnx_build.txt 2>&1 && echo built || { echo BUILD FAILED; cat $R/qnx_build.txt; exit 1; }
echo "== deploy"; scripts/qnx_stack.sh stop >/dev/null; scripts/qscp.sh build/qnx/* tests/qnx/fi_tests.sh >/dev/null && echo deployed
echo "== QNX unit tests"; scripts/qssh.sh 'cd /data/safedose; ./unit_tests; uname -a' </dev/null > $R/unit_qnx_run.txt; grep SUMMARY $R/unit_qnx_run.txt
echo "== QNX fault injection"; scripts/qssh.sh 'cd /data/safedose && sh ./fi_tests.sh 2>/dev/null' </dev/null > $R/fi_qnx_run.txt; grep SUMMARY $R/fi_qnx_run.txt
echo "== gateway + security"; scripts/qnx_stack.sh start-fresh >/dev/null
scripts/tunnel.sh & TP=$!; sleep 2
python3 tests/gw/gw_test.py > $R/gw_security_run.txt 2>&1; grep SUMMARY $R/gw_security_run.txt
kill $TP 2>/dev/null; scripts/qnx_stack.sh stop >/dev/null
if [ -d bridge/test ]; then echo "== bridge tests"; (cd bridge && node --test > ../$R/bridge_run.txt 2>&1); grep -E "(tests|pass|fail) [0-9]+$" $R/bridge_run.txt; fi
RUN="${1:-}"; if [ -n "$RUN" ]; then mkdir -p $R/$RUN; cp $R/unit_host_run.txt $R/qnx_build.txt $R/unit_qnx_run.txt $R/fi_qnx_run.txt $R/gw_security_run.txt $R/bridge_run.txt $R/$RUN/; echo "reports copied to $R/$RUN"; fi
echo "== failures:"; grep -h "RESULT .* FAIL" $R/unit_*_run.txt $R/fi_qnx_run.txt $R/gw_security_run.txt || echo none
