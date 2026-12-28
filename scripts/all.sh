#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# all.sh -- everything for one architecture (ARCH): runtime, qtbase, the test programs (images in out/ARCH)
. /q/scripts/env.sh
bash /q/scripts/rt.sh > /q/logs/rt-$ARCH.log 2>&1 || { tail -5 /q/logs/rt-$ARCH.log; exit 1; }
bash /q/scripts/qtbase.sh || exit 1
bad=0
t() { "$@" > /tmp/t.log 2>&1 || { bad=1; echo "== $*"; grep -iE "error|undefined" /tmp/t.log | head -5; }; }
t bash /q/scripts/native.sh -c /q/port/tests/freeram.cpp -o /tmp/freeram.o
t python3 /q/port/toolchain/p64ld.py --exe -o $IMG/freeram.exe /tmp/freeram.o; cp $IMG/freeram.exe /q/out/$ARCH/
t bash /q/scripts/test.sh cxxtest
for n in qtcoretest qtaotest qtguitest qttexttest; do t bash /q/scripts/qtest.sh $n; done
ls -la /q/out/$ARCH; exit $bad
