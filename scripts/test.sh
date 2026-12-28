#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# test.sh NAME [UID3] [LIBS...] -- compile port/tests/NAME.cpp and link it; the image goes to out/ for the VM's disk
. /q/scripts/env.sh
set -e
N=$1; U=${2:-0xE7016A10}; shift; shift || true
$W/bin/pp-g++ -std=gnu++20 -O2 ${CXX_EXTRA:-} -c /q/port/tests/$N.cpp -o /tmp/$N.o
python3 /q/port/toolchain/p64ld.py --exe --uid3 $U --heap 0x100000,0x4000000 --stack 0x14000 -o $IMG/$N.exe /tmp/$N.o "$@"
mkdir -p /q/out/$ARCH$V; cp $IMG/$N.exe $IMG/phestdcxx.dll /q/out/$ARCH$V/
ls -la /q/out/$ARCH$V
