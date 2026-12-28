#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# qtest.sh NAME ["CAPTION"] -- a Qt test program or an example (port/tests/NAME.cpp or port/examples/NAME.cpp, NAME_native.cpp for native Symbian code; UID3 from uids.tsv): moc,
# compile, link; the images go to out/. A program that includes QtGui or QtWidgets gets those libraries, the platform plug-in and a
# registration as an application (out/root). Plug-ins: the images to out/ARCH, their stubs to out/root/resource/qt6/plugins.
. /q/scripts/env.sh
set -e
N=$1; I=/qt/inst-$ARCH$V; S=$(ls /q/port/{tests,examples}/$N.cpp 2>/dev/null || true)
BS=$(ls -d /qt/{qtbase,qtsvg,qtdeclarative}-$ARCH$V 2>/dev/null || true)	# the images come from the build folders, the headers are installed
lib() { for b in $BS; do ls $b/lib/$1.dll 2>/dev/null || true; done; }
LIBS=$(lib Qt6Core); MODS=QtCore; SYS=; CXXN="$W/bin/sym-g++"
[ -n "$LIBS" ] || { echo "no Qt6Core.dll"; exit 1; }
grep -q '#include <QtNetwork>' $S && { MODS="$MODS QtNetwork"; LIBS="$LIBS $(lib Qt6Network)"; }
if grep -qE '#include <Qt(Widgets|Gui|Svg|SvgWidgets|Qml|Quick)>' $S; then
	MODS="$MODS QtGui"; LIBS="$LIBS $(lib Qt6Gui)"; SYS="-lavkon -leikcoctl -leikcore -leikctl -leikdlg -lcone -lws32 -lfbscli -lgdi -laknskins -laknskinsrv"
	grep -q '#include <QtWidgets>' $S && { MODS="$MODS QtWidgets"; LIBS="$LIBS $(lib Qt6Widgets)"; }
	grep -qE '#include <Qt(Svg|Quick)>' $S && [ -n "$(lib Qt6Svg)" ] && { MODS="$MODS QtSvg"; LIBS="$LIBS $(lib Qt6Svg)"; }
	grep -q '#include <QtQuick>' $S && { MODS="$MODS QtNetwork QtQml QtQmlIntegration QtQmlModels QtQmlMeta QtQuick"; LIBS="$LIBS $(lib Qt6Network) $(lib Qt6Qml) $(lib Qt6QmlModels) $(lib Qt6QmlMeta) $(lib Qt6Quick)"; STACK=0x100000; }
	CXXN="bash /q/scripts/native.sh"; GUI=1; UID2="--uid2 0x100039CE"		# KUidApp
fi
grep -qs "<es_sock.h>" /q/port/tests/${N}_native.cpp && SYS="$SYS -lesock -linsock"
D=/tmp/$N; mkdir -p $D
INC="-I$I/include -I/qt/src/qtbase/mkspecs/phorepoc-g++"; grep -q "QT_FEATURE_opengl 1" $I/include/QtGui/qtgui-config.h && INC="$INC -I$SYSIMG/gl"; for m in $MODS; do INC="$INC -I$I/include/$m"; done
# (a module of which only single libraries are built is not installed)
for b in $BS; do [ -d $b/include ] && for m in . $MODS; do [ -d $b/include/$m ] && INC="$INC -I$b/include/$m"; done; done
/qt/host/libexec/moc -D__symbian__ -DQ_OS_UNIX $INC -I/q/port/include $S -o $D/$N.moc
$W/bin/pp-g++ -std=gnu++20 -O2 -DQT_CORE_LIB -DQT_NO_DEBUG $INC -I$D -c $S -o $D/$N.o
O=$D/$N.o
if [ -f /q/port/tests/${N}_native.cpp ]; then $CXXN -I/q/port/include -idirafter $PHOREPOC_SYMBIAN/symbian-2010/oss.API_REF.Public_API/epoc32/include -c /q/port/tests/${N}_native.cpp -o $D/native.o; O="$O $D/native.o"; fi
python3 /q/port/toolchain/p64ld.py --exe ${UID2:-} --heap 0x100000,0x8000000 --stack ${STACK:-0x40000} -o $IMG/$N.exe $O $LIBS $SYS
mkdir -p /q/out/$ARCH$V; cp $IMG/$N.exe $IMG/phestdcxx.dll /q/out/$ARCH$V/; cp $(ls -d $(printf "%s/lib/*.dll %s/plugins/*/*.dll " $(for b in $BS; do echo $b $b; done)) 2>/dev/null) /q/out/$ARCH$V/
P=/q/out/root/resource/qt6/plugins; rm -rf $P
for k in $(ls -d $(printf '%s/plugins/*/ ' $BS) 2>/dev/null); do n=$(basename $k); mkdir -p $P/$n; cp $k*.qtplugin $P/$n/; done
grep -q '#include <QtQuick>' $S && bash /q/scripts/qml.sh
if [ -n "${GUI:-}" ]; then
	U=$(awk -v n=$N '$1 == n { print $2 }' /q/port/toolchain/uids.tsv); C=${2:-$N}; ICON=
	R=/q/out/root; mkdir -p $R/private/10003a3f/import/apps $R/resource/apps
	if [ -f ${S%.cpp}.svg ]; then	# an icon: SVG-Tiny
		python3 $PHOREPOC_PDK/tools/app_icon_mif.py ${S%.cpp}.svg $R/resource/apps/$N.mif
		ICON="number_of_icons = 1; icon_file = \"\\\\resource\\\\apps\\\\$N.mif\"; "
	fi
	printf '#include <appinfo.rh>\nUID2 KUidAppRegistrationResourceFile\nUID3 %s\nRESOURCE APP_REGISTRATION_INFO\n{\napp_file = "%s";\nlocalisable_resource_file = "\\\\resource\\\\apps\\\\%s_loc";\nlocalisable_resource_id = 1;\n}\n' $U $N $N > $D/${N}_reg.rss
	printf '#include <appinfo.rh>\nRESOURCE LOCALISABLE_APP_INFO\n{\nshort_caption = "%s";\ncaption_and_icon = CAPTION_AND_ICON_INFO { caption = "%s"; %s};\n}\n' "$C" "$C" "$ICON" > $D/${N}_loc.rss
	for f in reg loc; do
		python3 $PHOREPOC_PDK/tools/rsc.py $D/${N}_$f.rss $D/${N}_$f.rsc -I $T/build/epoc32/include || exit 1
	done
	cp $D/${N}_reg.rsc $R/private/10003a3f/import/apps/; cp $D/${N}_loc.rsc $R/resource/apps/
	find $R -type f | xargs ls -la
fi
ls -la /q/out/$ARCH$V
