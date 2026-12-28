#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# accept.sh [NAME WORD...] -- the three console tests without the port's own versions of what WORD... names (SYSTEM in env.sh), as another build
# next to the first: /qt/*-x64-NAME, out/x64-NAME. Default: bare, all words
V=-${1:-bare}; shift; export V SYSTEM="${*:-tls once clock memalign align16}"
. /q/scripts/env.sh
if [ ! -d $W/build ]; then cp -a /qt/cxx-$ARCH/. $W/ && cp -a /qt/lib-$ARCH/. $OUT/ || exit 1; fi
bash /q/scripts/rt.sh > /q/logs/rt$V.log 2>&1; echo "rt $?"; tail -3 /q/logs/rt$V.log
QTCFG="-DFEATURE_gui=OFF -DFEATURE_widgets=OFF" bash /q/scripts/qtbase.sh Core
for t in cxxtest; do bash /q/scripts/test.sh $t 2>&1 | grep -E "rror|ndefined"; done
for t in qtcoretest qtaotest; do bash /q/scripts/qtest.sh $t 2>&1 | grep -E "rror|ndefined"; done
ls -la /q/out/$ARCH$V
