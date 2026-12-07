#!/bin/bash
# Build all SafeDose QNX programs inside the qnx-build container (QNX SDP 8.0, x86_64).
set -euo pipefail
cd "$(dirname "$0")/.."
docker exec qnx-build bash -c '
set -e
cd /work/SafeDose
source /work/qnx800/qnxsdp-env.sh >/dev/null
CC="qcc -Vgcc_ntox86_64 -std=gnu11 -Wall -Wextra -Werror -O2 -g"
C=qnx/common
mkdir -p build/qnx
$CC -o build/qnx/flowsensor   qnx/flowsensor/main.c   $C/sd_crc16.c $C/sd_util.c $C/sd_log.c $C/sd_names.c -lslog2
$CC -o build/qnx/safedose_ctl qnx/safedose_ctl/main.c $C/sd_crc16.c $C/sd_util.c $C/sd_log.c $C/sd_names.c $C/sd_state.c $C/sd_validate.c $C/sd_events.c -lslog2
$CC -o build/qnx/safedose_sup qnx/safedose_sup/main.c $C/sd_util.c $C/sd_log.c $C/sd_names.c $C/sd_policy.c -lslog2
$CC -o build/qnx/sd_cli       qnx/tools/sd_cli.c      $C/sd_util.c $C/sd_names.c $C/sd_events.c
if [ -f qnx/safedose_gw/main.c ]; then
$CC -o build/qnx/safedose_gw  qnx/safedose_gw/main.c  $C/sd_util.c $C/sd_log.c $C/sd_names.c $C/sd_events.c $C/sd_sha256.c -lslog2 -lsocket -lm
fi
$CC -o build/qnx/unit_tests   tests/unit/test_main.c  $C/sd_crc16.c $C/sd_names.c $C/sd_state.c $C/sd_validate.c $C/sd_events.c $C/sd_policy.c $C/sd_sha256.c
ls -l build/qnx
'
