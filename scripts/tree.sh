#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# tree.sh -- the port's build directory beside the image's (read-only) one: the exported headers by link, the 64-bit header views made
# here, and a snapshot of the system libraries' link files (ELF + export list) the port links against.
. /q/scripts/env.sh
set -eu
SB=${SB:-$T/build}
B=$PHOREPOC_BUILD; mkdir -p $B $SYSIMG
for d in epoc32 osview; do [ -e $B/$d ] || ln -s $SB/$d $B/$d; done
[ -d $B/casefix ] || mkdir $B/casefix		# the case-folded mirror is only the registry build's last fallback
for f in ${SYSLIBS:-euser hal efsrv bafl libc libm libpthread libdl pheeh charconv ws32 fbscli bitgdi gdi cone esock insock c32 flogger centralrepository apgrfx apparc eikcore etext fntstr clipboard libEGL libGLESv2 phgl libz estor syslangutil featmgr sysutil platformenv apmime commonengine avkon aknlayout2 aknskins aknskinsrv egul eikcoctl eikctl eikdlg fepbase ptiengine uiklaf}; do
	r=$f.dll
	if [ -f $SB/${ARCH}img/$r.elf ]; then
		${CROSS}objcopy --strip-debug $SB/${ARCH}img/$r.elf $SYSIMG/$r.elf; cp $SB/${ARCH}img/$r.lp64.def $SYSIMG/
	else echo "no $r"; fi
done
# the headers of OpenGL ES and EGL (Khronos, by way of Mesa), and the two libraries as files that CMake can find
M=${MESA:-$T/mesa-symbian/mesa}/include; mkdir -p $SYSIMG/gl	# (only OPENGL=1 needs them)
if [ -d $M ]; then for d in EGL GLES2 GLES3 KHR; do cp -r $M/$d $SYSIMG/gl/; done; touch $SYSIMG/libEGL.dll $SYSIMG/libGLESv2.dll; fi
cp $SB/ehrt-$ARCH/libgcc_eh.a $SB/ehrt-$ARCH/libsupc++.a $OUT/
ls $SYSIMG | wc -l; du -sh $SYSIMG
