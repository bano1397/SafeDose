#!/bin/bash
# Forward Mac 127.0.0.1:17100 -> QNX guest gateway 127.0.0.1:7100 over the existing SSH port forward.
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
exec ssh -i "${QNX_SSH_KEY:-$ROOT/.ssh-qnx/id_ed25519}" -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
  -o ExitOnForwardFailure=yes -o ServerAliveInterval=15 -N -L 127.0.0.1:17100:127.0.0.1:7100 -p 2222 root@127.0.0.1
