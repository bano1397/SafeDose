#!/bin/bash
# Copy files to the QNX guest run dir. Usage: scripts/qscp.sh file... (to /data/safedose/)
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
exec scp -i "${QNX_SSH_KEY:-$ROOT/.ssh-qnx/id_ed25519}" -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -P 2222 "$@" root@127.0.0.1:/data/safedose/
