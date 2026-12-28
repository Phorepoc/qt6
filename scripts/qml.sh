#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# qml.sh -- (container) the QML modules that are built, as a package has them: for each a folder \resource\qt6\qml\QtQuick\... in out/root
# with its qmldir and the stub of its plug-in, and the plug-in's image in out/ARCH. A module's .qml files are compiled into its library, so
# the folder does not need them. A module without its plug-in is left out: its import then says that it is not installed.
. /q/scripts/env.sh
R=/q/out/root/resource/qt6/qml; rm -rf $R; mkdir -p /q/out/$ARCH$V
B=/qt/qtdeclarative-$ARCH$V/qml; [ -d $B ] || exit 0
cd $B; n=0
while read -r q; do
	d=${q%/qmldir}; p=$(awk '$1 == "optional" { sub("optional ", "") } $1 == "plugin" { print $2; exit }' $q)
	s=$d/qt6_qml_$(awk '$1 == "module" { gsub("[.]", "_", $2); print $2 }' $q); [ -n "$p" ] && [ -f $s.dll ] && [ -f $s.qtplugin ] || continue
	mkdir -p $R/$d; cp $q $R/$d/; cp $s.qtplugin $R/$d/$p.qtplugin; cp $s.dll /q/out/$ARCH$V/
	n=$((n + 1)); echo "  $d: $(basename $s.dll) $(stat -c %s $s.dll)"
done < <(find . -name qmldir | sed 's#^\./##' | sort)
echo "$n QML modules, $(du -sb $R 2>/dev/null | cut -f1) bytes of folders"
