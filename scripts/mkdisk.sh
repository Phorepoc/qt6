#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# mkdisk.sh [FILE...] -- (container) vm/test.vdi: vm/base.vdi with the port's images in C:\sys\bin and out/root over the disk's root.
# DISK=FOLDER: only what is in that folder of the repository, over the root (a test of the packages)
set -eu
export MTOOLS_SKIP_CHECK=1
R=/tmp/d.raw; qemu-img convert -O raw /q/vm/base.vdi $R
OFF=$(python3 -c "
import struct
b=open('$R','rb').read(512)
print(0 if b[54:57]==b'FAT' or b[82:85]==b'FAT' else struct.unpack('<I',b[454:458])[0]*512)")
for d in sys sys/bin Data; do mmd -i $R@@$OFF "::/$d" 2>/dev/null || true; done
D=${DISK:-}
if [ -z "$D" ]; then D=out/root; [ $# -gt 0 ] || set -- /q/out/x64/*; fi
for f in "$@"; do mcopy -o -i $R@@$OFF "$f" ::/sys/bin/; done
[ -d "/q/$D" ] && [ -n "$(ls "/q/$D")" ] && mcopy -s -o -Q -i $R@@$OFF "/q/$D"/* ::/
mdir -i $R@@$OFF ::/sys/bin | tail -6; mdir -i $R@@$OFF ::/ | tail -2
rm -f /q/vm/test.vdi; qemu-img convert -O vdi $R /q/vm/test.vdi
