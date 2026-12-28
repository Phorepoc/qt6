#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# emu.sh build | start [FILE...] | terminal | put N FILE | run "COMMAND" [SECONDS] | tap X Y | key NAME... | hold NAME SECONDS | text TEXT | shot NAME | log [PATTERN] | stop --
# (on the PC) the arm64 system in QEMU: the bench of Phorepoc/adaptation-arm64 (tests/bench) with the port's files on its disk. It is slow,
# so it says whether something works, not how fast. EMU_REPOS = a folder with adaptation-arm64, kernel-lp64, core and pdk beside each other.
# EMU_BASE = the 2010 sources, if they are not in core/symbian there, EMU_BENCH = another tests/bench
#   build  the emulator's kernel with the ROM of the arm64 image (SYSTEM_TREE), into the volume qt6-emu
#   put    another program as slotN.exe (1 to 6) for the running system, before its first start
#   terminal  opens Terminal from the home screen: the menu, Applications, its icon
#   start  a new disk, boot, wait until the system is up (about 2 minutes)
. "$(dirname "$0")/local.sh"
C=qt6-emu; L=$Q/vm/emu.log; IMG=ghcr.io/phorepoc/arm:latest
export MSYS_NO_PATHCONV=1
qmp() { docker exec $C python3 /q/scripts/emu/qmp.py /o/qmp.sock "$@"; }
lines() { tr -d '\0' < "$L" | wc -l; }
since() { tr -d '\0' < "$L" | tail -n +$(($1 + 1)) | tr -d '\r'; }
case $1 in
build)
	: "${EMU_REPOS:?set it in scripts/local.env}"
	drun 1500 qt6-emub --memory 6g --cpus 4 -v "$EMU_REPOS:/hv:ro" -v "${EMU_BASE:-$EMU_REPOS/core/symbian}:/base:ro" -v "$SYSTEM_TREE:/w:ro" -v qt6-emu:/o \
		-v "${EMU_BENCH:-$EMU_REPOS/adaptation-arm64/tests/bench}:/b:ro" -v "$QW/scripts/emu:/e:ro" -v "$QW:/q:ro" -w /b "$IMG" timeout 1400 bash /e/build.sh ;;
start)
	shift
	docker rm -f $C > /dev/null 2>&1
	docker run -d --rm --name $C --memory 4g --cpus 4 -v "$QW:/q" -v qt6-emu:/o -e DISK="${DISK:-}" "$IMAGE" bash /q/scripts/emu/boot.sh "${T:-3000}" "$@" > /dev/null || exit 1
	sleep 8; t0=$SECONDS
	until tr -d '\0' < "$L" | grep -aq '\[menuwarm\] done'; do
		sleep 3; [ $((SECONDS - t0)) -lt 700 ] || { echo "NOT UP after 700 s"; tail -3 "$L" | cut -c1-200; exit 1; }
		docker inspect $C > /dev/null 2>&1 || { echo "the emulator ended"; tail -3 "$L" | cut -c1-200; exit 1; }
	done
	echo "up after $((SECONDS - t0)) s" ;;
run)
	n=$(lines); qmp text "$2"; qmp key ret; t0=$SECONDS
	until since "$n" | grep -aqE "${DONE:-done, [0-9]+ failures|Panic|PANIC|EXCEPTION}"; do
		sleep 2; [ $((SECONDS - t0)) -lt "${3:-120}" ] || { echo "(no end mark within ${3:-120} s)"; break; }
	done
	sleep 2; echo "($((SECONDS - t0)) s)"
	since "$n" | grep -aE "${TAG:-cxxtest|qt|Qt|QT|anic|exit\\]|xception|KERN|USER|aulty|ldr|Load}" | cut -c1-240 | head -${N:-140} ;;
put) docker exec $C python3 /q/scripts/emu/slot.py put /o/qt6.img "$2" "/q/$3" ;;
tap | key | hold | text) qmp "$@" ;;
shot) qmp shot "/q/shots/$2.png"; echo "shots/$2.png" ;;
log) tr -d '\0' < "$L" | grep -aE "${2:-.}" | tail -${N:-40} | cut -c1-240 ;;
terminal)
	qmp key f10; sleep 20; qmp tap 60 510; sleep 22
	for i in down down down down down down down down down up up up up; do qmp key $i; done; sleep 10; qmp key ret; sleep 14
	qmp shot /q/shots/a64-terminal.png ;;
stop) qmp quit ;;
esac
