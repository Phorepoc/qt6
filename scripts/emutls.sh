#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# emutls.sh -- the compiler plug-in for emulated TLS, and the proof that it does what it says
. /q/scripts/env.sh
set -eu
[ "$ARCH" = arm64 ] && M="${M:--mcmodel=large -fno-pic}"; M=${M:--m64 -mno-red-zone -mcmodel=large}
P=$W/emutls.so; X=${CROSS}g++
D=$($X -print-file-name=plugin)/include
ls -la $D/gcc-plugin.h || { echo "no plug-in headers for $X in this image"; exit 1; }
g++ -O2 -shared -fPIC -fno-rtti -I $D /q/port/toolchain/emutls_plugin.cc -o $P
printf 'struct S { S(); ~S(); int v; }; thread_local S s; static thread_local int n = 7; __thread int* p; extern thread_local int far; int f() { return s.v + ++n + *p + far; }\n' > /tmp/t.cpp
$X -O2 $M -fplugin=$P -c /tmp/t.cpp -o /tmp/t.o
${CROSS}nm -C /tmp/t.o; ${CROSS}objdump -h /tmp/t.o | grep -c tdata || true
${CROSS}objdump -dr /tmp/t.o | grep -E "%fs|TPOFF|tpidr" | head -3 || true
