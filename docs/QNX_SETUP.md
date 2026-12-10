# Setting up QNX for SafeDose (from scratch)

This is how the QNX side used in every clean run was set up. You need your own QNX SDP 8.0 licence (the free non-commercial licence works). Nothing licence-related is in this repository.

## Folder layout
The scripts expect one parent folder that holds the repository and the QNX pieces:
```
<parent>/
  SafeDose/                 this repository
  qnx800/                   QNX SDP 8.0 (installed in step 2)
  qnx-setup-*-linux.run     the QNX Software Center installer you download from myQNX
  vm/qemu-x86_64/           the QNX QEMU image (step 4)
  .ssh-qnx/id_ed25519       SSH key for the guest (step 3)
```
To keep the key somewhere else, set `QNX_SSH_KEY=/path/to/key` before running the scripts.

## 1. Build container (Docker, Ubuntu 22.04 amd64)
```bash
SafeDose/tools/qnx-docker/build-image.sh
SafeDose/tools/qnx-docker/create-container.sh   # container 'qnx-build', <parent> mounted at /work
```

## 2. Install QNX SDP 8.0 into the container
```bash
docker exec -it qnx-build bash /work/SafeDose/tools/qnx-docker/install-sdp.sh
```
You accept the licence and type your own myQNX details; nothing is stored.

## 3. SSH key for the guest
```bash
mkdir -p <parent>/.ssh-qnx && ssh-keygen -t ed25519 -N '' -f <parent>/.ssh-qnx/id_ed25519
```

## 4. QNX 8.0 x86_64 QEMU image
Inside the container:
```bash
source /work/qnx800/qnxsdp-env.sh
mkdir -p /work/vm/qemu-x86_64 && cd /work/vm/qemu-x86_64
mkqnximage --type=qemu --arch=x86_64 --hostname=qnxdemo --ssh-ident=/work/.ssh-qnx/id_ed25519.pub
```
The only non-default options used were the host name and the SSH public key, which lets `root` log in with that key.

## 5. Boot the guest and prepare it (on the Mac, needs QEMU)
```bash
SafeDose/tools/run-qnx-x86_64.sh        # keep this terminal open; SSH on 127.0.0.1:2222
SafeDose/scripts/qssh.sh 'mkdir -p /data/safedose && uname -a'
```

## 6. Build, test, run
```bash
cd SafeDose
(cd dashboard && npm install)
scripts/build.sh          # qcc in the qnx-build container
scripts/run_tests.sh      # deploys to /data/safedose, then runs every suite
scripts/run_demo.sh       # stack + tunnel + bridge + dashboard at http://127.0.0.1:5173
```
`run_tests.sh` deploys the binaries. If you go straight to `run_demo.sh`, deploy first with `scripts/qscp.sh build/qnx/*`.

Requirements on the Mac: Docker, QEMU (`qemu-system-x86_64`), Node 18 or newer (tested with Node 24), Python 3.
