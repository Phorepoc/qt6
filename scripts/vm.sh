#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# vm.sh start [FILE...] | run "COMMAND" [SECONDS] | shot NAME | tap X Y [WAIT] | code CODE... | text "TEXT" | mouse X Y [BUTTONS [WHEEL]] | drag X Y TOX TOY |
#       log [PATTERN] | terminal | stop -- (on the PC) the port's own virtual machine in VirtualBox, made at the first start
#   start  a disk from vm/base.vdi with the images of out/x64 (or FILE...) in C:\sys\bin and out/root/* over its root; boot vm/$ISO, open Terminal
#   run    type a command into Terminal, wait up to SECONDS for "done" lines of it, print what it logged
# X and Y count the pixels of the phone's screen (640 x 360)
. "$(dirname "$0")/local.sh"
L=$Q/vm/serial.log
K=2                                                  # the 64-bit image shows two pixels for one
mkdir -p "$Q/vm" "$Q/shots"
vbox() { "$VBOXMANAGE" "$@"; }
code() { vbox controlvm "$VM" keyboardputscancode "$@" > /dev/null; sleep 0.4; }
mouse() { powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$QW/scripts/mouse.ps1" -X $(($1 * K)) -Y $(($2 * K)) -Buttons "${3:-0}" -Wheel "${4:-0}" -Vm "$VM"; }	# (by name: PowerShell takes a bare -2 for the name of a parameter)
tap() { mouse "$1" "$2" 1; sleep "${3:-2}"; }
shot() { vbox controlvm "$VM" screenshotpng "$QW/shots/$1.png" 2> /dev/null; echo "shots/$1.png"; }
# (the system has a British keyboard: the key of a backslash is another one than VirtualBox takes)
text() {
	local s=$1
	while [ -n "$s" ]; do
		if [ "${s:0:1}" = "\\" ]; then code 56 d6; s=${s:1}; continue; fi
		local p=${s:0:4}; p=${p%%"\\"*}; vbox controlvm "$VM" keyboardputstring "$p"; s=${s:${#p}}; sleep 0.8
	done
	sleep 1
}
stop() { vbox controlvm "$VM" poweroff; }
# made once (ACCEL3D=on at the start: with 3D): 1 GB, 2 processors, the serial port into a file, a disk and a DVD drive on IDE, an Intel network card behind NAT, no sound
machine() {
	vbox showvminfo "$VM" > /dev/null 2>&1 || {
		vbox createvm --name "$VM" --ostype Other_64 --register > /dev/null
		vbox storagectl "$VM" --name IDE --add ide
	}
	vbox modifyvm "$VM" --memory 1024 --cpus 2 --ioapic on --boot1 dvd --boot2 none --rtc-use-utc on --graphicscontroller vmsvga \
		--accelerate3d "${ACCEL3D:-off}" --vram $([ "${ACCEL3D:-off}" = on ] && echo 128 || echo 16) --nic1 nat --nictype1 82540EM --audio-enabled on --audio-driver null --audio-controller ac97 \
		--uart1 0x3F8 4 --uartmode1 file "$QW/vm/serial.log"
	vbox setextradata "$VM" CustomVideoMode1 640x360x32
	vbox setextradata "$VM" CustomVideoMode2 1280x720x32
	vbox storageattach "$VM" --storagectl IDE --port 1 --device 0 --type dvddrive --medium "$QW/vm/${ISO:-phorepoc.iso}"
}
open_terminal() {
	local n; n=$(tr -d '\0' < "$L" | wc -l)
	for t in 1 2 3 4; do
		sleep 3; code 44 c4; sleep 5; tap 371 240 4; for i in $(seq 15); do code e0 50 e0 d0; done; sleep 1
		[ $((t % 2)) = 1 ] && tap 53 240 5 || { code e0 48 e0 c8; code e0 48 e0 c8; sleep 1; tap 53 100 5; }	# (one more row with some programs)
		tr -d '\0' < "$L" | tail -n +$((n + 1)) | grep -aq 'e7015900.Terminal' && { sleep 2; shot terminal; exit; }
		code 41 c1; sleep 1; code 42 c2; sleep 3			# out of what opened instead
	done
	echo "no Terminal"; exit 1
}
case $1 in
start)
	shift; stop > /dev/null 2>&1
	for f in base.vdi "${ISO:-phorepoc.iso}"; do [ -s "$Q/vm/$f" ] || { echo "vm/$f is missing, see README.md"; exit 1; }; done
	vbox storageattach "$VM" --storagectl IDE --port 0 --device 0 --medium none > /dev/null 2>&1
	vbox closemedium disk "$QW/vm/test.vdi" > /dev/null 2>&1	# the disk is new each time
	drun 95 qt6-disk --memory 1g --cpus 1 -e DISK="${DISK:-}" -v "$QW:/q" "$IMAGE" bash /q/scripts/mkdisk.sh "$@" || exit 1
	machine || exit 1
	vbox storageattach "$VM" --storagectl IDE --port 0 --device 0 --type hdd --medium "$QW/vm/test.vdi" || exit 1
	: > "$L"; vbox startvm "$VM" --type headless | tail -1
	t0=$SECONDS
	until tr -d '\0' < "$L" | grep -aq '\[menuwarm\] done'; do
		sleep 2; [ $((SECONDS - t0)) -lt 120 ] || { echo "NOT UP after 120 s"; tail -3 "$L"; exit 1; }
	done
	echo "up after $((SECONDS - t0)) s"
	open_terminal ;;
terminal) open_terminal ;;
run)
	n=$(tr -d '\0' < "$L" | wc -l); text "$2"; code 1c 9c; t0=$SECONDS
	until tr -d '\0' < "$L" | tail -n +$((n + 1)) | grep -aqE "${DONE:-done, [0-9]+ failures|Panic|PANIC|EXCEPTION}"; do
		sleep 1; [ $((SECONDS - t0)) -lt "${3:-30}" ] || { echo "(no end mark within ${3:-30} s)"; break; }
	done
	sleep 1; tr -d '\0' < "$L" | tail -n +$((n + 1)) | tr -d '\r' | grep -aE "${TAG:-cxxtest|qt|Qt|QT|anic|exit\\]|xception|KERN|USER|aulty|ldr|Load}" | grep -av '\[phecomp\]\|wnredraw' | cut -c1-240 | head -${N:-140} ;;
shot) shot "$2" ;;
tap) tap "$2" "$3" "$4" ;;
code) shift; code "$@" ;;
mouse) shift; mouse "$@" ;;
drag) powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$QW/scripts/mouse.ps1" -X $(($2 * K)) -Y $(($3 * K)) -Buttons 1 -Vm "$VM" -ToX $(($4 * K)) -ToY $(($5 * K)) ;;
text) text "$2" ;;
log) tr -d '\0' < "$L" | grep -aE "${2:-.}" | tail -${N:-40} | cut -c1-240 ;;
stop) stop ;;
esac
