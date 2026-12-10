#!/bin/bash
# Runs INSIDE the qnx-build container. You accept the QNX licence and type your own myQNX
# credentials; they are read from the terminal, never echoed, written to disk or logged.
# Put the QNX Software Center installer (qnx-setup-*-linux.run, from myQNX) in the folder above this repo first.
set -e
export HOME=/work   # the Java installer cannot use a symlinked ~/.qnx
INSTALLER=$(ls /work/qnx-setup-*-linux.run 2>/dev/null | head -1)
CLT=/work/qnxsoftwarecenter/qnxsoftwarecenter_clt
if [ ! -x "$CLT" ]; then
  [ -n "$INSTALLER" ] || { echo "Put qnx-setup-*-linux.run in the folder above SafeDose first."; exit 1; }
  echo "== Step 1: QNX Software Center licence. Read it, press q, then type y to accept. =="
  sh "$INSTALLER" -- --target /work --disable-auto-start
fi
read -p "myQNX email: " MYQNX_USER
read -s -p "myQNX password: " MYQNX_PASSWORD; echo
read -p "Licence key to activate (Enter to skip if already active): " QNX_KEY
[ -n "$QNX_KEY" ] && "$CLT" -activateLicenseKey "$QNX_KEY" -myqnx.user="$MYQNX_USER" -myqnx.password="$MYQNX_PASSWORD"
"$CLT" -mirrorBaseline qnx800 -myqnx.user="$MYQNX_USER" -myqnx.password="$MYQNX_PASSWORD"
"$CLT" -destination /work/qnx800 -installBaseline com.qnx.qnx800 -myqnx.user="$MYQNX_USER" -myqnx.password="$MYQNX_PASSWORD"
unset MYQNX_PASSWORD QNX_KEY
ls /work/qnx800
