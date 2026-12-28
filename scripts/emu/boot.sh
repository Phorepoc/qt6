#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# boot.sh SECONDS [FILE...] -- (container) QEMU's `virt` machine with the arm64 image of emu.sh build and a new disk C: that has the port's
# images in \sys\bin and out/root over its root (DISK=FOLDER: only what is in that folder). The driver takes the disk without partitions.
set -eu
T=$1; shift
export MTOOLS_SKIP_CHECK=1
R=/o/qt6.img; S=/o/qmp.sock; O=/o/ui/new
rm -f $R $S; truncate -s 512M $R; mformat -i $R -F -c 8 -h 16 -s 63 -T 1048576 ::
D=${DISK:-}
if [ -z "$D" ]; then D=out/root; [ $# -gt 0 ] || set -- /q/out/arm64/*; fi
for d in sys sys/bin Data; do mmd -i $R "::/$d" 2>/dev/null || true; done
for f in "$@"; do mcopy -o -i $R "$f" ::/sys/bin/; done
[ -d "/q/$D" ] && [ -n "$(ls "/q/$D")" ] && mcopy -s -o -Q -i $R "/q/$D"/* ::/
mkdir -p /tmp/s; python3 /q/scripts/emu/slot.py make /tmp/s; mcopy -o -i $R /tmp/s/slot*.exe ::/sys/bin/
mdir -i $R ::/sys/bin | tail -2
: > /q/vm/emu.log
exec timeout -k 3 "$T" qemu-system-aarch64 -M virt,gic-version=2,virtualization=on -cpu cortex-a53 -smp "${SMP:-4}" -m "${MEM:-2G}" -display none \
	-device ramfb -device virtio-keyboard-device -device virtio-tablet-device -qmp "unix:$S,server,nowait" -monitor none \
	-drive "if=none,id=c,file=$R,format=raw" -device virtio-blk-device,drive=c -serial file:/q/vm/emu.log -kernel $O/k/Image -net none < /dev/null
