#!/bin/bash
# Run a command on the QNX QEMU guest. Usage: scripts/qssh.sh 'cmd'
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
exec ssh -i "${QNX_SSH_KEY:-$ROOT/.ssh-qnx/id_ed25519}" -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=10 -p 2222 root@127.0.0.1 "$@"
