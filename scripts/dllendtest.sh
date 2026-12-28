#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# dllendtest.sh -- port/tests/dllendtest.cpp as a library and as a program, and ldrprobe, which has no C++ runtime of its own
. /q/scripts/env.sh
set -e
C="$W/bin/pp-g++ -std=gnu++20 -O2"
L="python3 /q/port/toolchain/p64ld.py"
$C -DPHQ_DLL -c /q/port/tests/dllendtest.cpp -o /tmp/l.o
echo dllend_use > /tmp/dllendtest.dll.def	# the program asks for number 1
$L --dll --uid3 0xE7016A1D --defs /tmp -o $IMG/dllendtest.dll /tmp/l.o
$C -c /q/port/tests/dllendtest.cpp -o /tmp/p.o
$L --exe --uid3 0xE7016A1E --heap 0x100000,0x4000000 --stack 0x14000 -o $IMG/dllendtest.exe /tmp/p.o
$W/bin/sym-g++ -I/q/port/include -c /q/port/tests/ldrprobe.cpp -o /tmp/r.o
$L --exe --uid3 0xE7016A1C --no-runtime-libs --heap 0x10000,0x400000 --stack 0x14000 -o $IMG/ldrprobe.exe /tmp/r.o
cp $IMG/dllendtest.dll $IMG/dllendtest.exe $IMG/ldrprobe.exe $IMG/phestdcxx.dll /q/out/$ARCH$V/
echo "dllendtest.sh: done"
