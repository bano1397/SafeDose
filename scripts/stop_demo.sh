#!/bin/bash
# Stop the Mac-side demo processes started by run_demo.sh. Add --qnx to also stop the QNX stack.
HERE="$(cd "$(dirname "$0")" && pwd)"
RUN="$HERE/../.run"
for n in vite bridge tunnel; do
  f="$RUN/$n.pid"
  if [ -f "$f" ]; then
    pid="$(cat "$f")"
    pkill -TERM -P "$pid" 2>/dev/null
    kill -TERM "$pid" 2>/dev/null && echo "stopped $n ($pid)"
    rm -f "$f"
  fi
done
[ "${1:-}" = "--qnx" ] && "$HERE/qnx_stack.sh" stop
exit 0
