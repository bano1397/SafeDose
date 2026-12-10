#!/bin/bash
# Creates the build container 'qnx-build'. It mounts the folder ABOVE this repository at /work,
# so the repository is /work/SafeDose and QNX SDP 8.0 goes in /work/qnx800 (see docs/QNX_SETUP.md).
PARENT="$(cd "$(dirname "$0")/../../.." && pwd)"
docker rm -f qnx-build >/dev/null 2>&1
docker create -it --name=qnx-build --platform linux/amd64 -v "$PARENT":/work qnx800-lean /bin/bash
docker start qnx-build
