#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# round.sh TARGET TEST -- (on the PC) one round of work on the platform plug-in: sync, build TARGET, build TEST, boot the VM, start TEST, picture
cd "$(dirname "$0")" || exit 2
bash presync.sh > /dev/null
SHOW=20 bash in.sh 900 gui sh.sh "bash /q/scripts/qtbase.sh $1 && bash /q/scripts/qtest.sh $2 'Qt test' > /tmp/t.log 2>&1 || { grep -E 'rror|undefined|p64ld' /tmp/t.log; exit 1; }" || exit 1
bash vm.sh stop > /dev/null 2>&1; bash vm.sh start | tail -2
bash vm.sh run freeram 10 | grep freeram
U=$(awk -v n=$2 '$1 == n { print substr($2, 3) }' ../port/toolchain/uids.tsv)
TAG='qtgui|qphorepoc|phq|anic|xception|KERN|exit type [12]' DONE='window is open|exit type [12]|not start' bash vm.sh run "phestart $U" 40
bash vm.sh shot ${3:-w1}
