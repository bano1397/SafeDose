#!/bin/bash
# Boots the QNX 8.0 x86_64 QEMU image made by mkqnximage in <folder above repo>/vm/qemu-x86_64
# (see docs/QNX_SETUP.md). SSH is forwarded to 127.0.0.1:2222. Exit the console with Ctrl-A then X.
cd "$(dirname "$0")/../../vm/qemu-x86_64" || { echo "QEMU image folder not found"; exit 1; }
exec qemu-system-x86_64 -smp 2 -cpu max -m 1024 -nographic -serial mon:stdio \
  -pidfile output/qemu.pid \
  -kernel output/ifs.bin \
  -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 \
  -netdev user,id=net0,hostfwd=tcp:127.0.0.1:2222-:22 -device virtio-net-pci,netdev=net0 \
  -object rng-random,filename=/dev/urandom,id=rng0 -device virtio-rng-pci,rng=rng0
