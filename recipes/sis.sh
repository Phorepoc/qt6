#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# sis.sh -- the pdk's package.yml runs it after prebuild.sh (package.conf); on the PC: bash scripts/in.sh 300 q ../recipes/local.sh
#   $PHOREPOC_BUILD/sis/qt6-<arch>.sis            "Qt 6": the libraries, plug-ins and QML modules, one for all programs
#   $PHOREPOC_BUILD/sis/qt6-examples-<arch>.sis   "Qt 6 examples": two programs in the menu; needs the first
# The finished files come from out/ (QT6_OUT), Qt's own texts from the sources (QT6_SRC). SIGN=DIR makes self-signed packages.
# Nothing of it is in an image of the system, and nothing replaces a file of the system.
set -eu
ARCH=${PHOREPOC_ARCH:?}
case "$ARCH" in arm64|x64) ;; *) echo "Qt 6 is 64-bit only: ARCH must be arm64 or x64 (got $ARCH)"; exit 1 ;; esac
R=$(cd "$(dirname "$0")/.." && pwd)
[ -d "$PHOREPOC_BUILD/qt6/q/out" ] && D=$PHOREPOC_BUILD/qt6/q || D=$R	# prebuild.sh made them there; else on a PC
OUT=${QT6_OUT:-$D/out}; SRC=${QT6_SRC:-$D/src}; S=$PHOREPOC_BUILD/sis; mkdir -p "$S"
V=$(cat "$R/VERSION"); PV=${PHOREPOC_PACKAGE_VERSION:-$V}
[ "${PV%%-*}" = "$V" ] || { echo "the package is $PV and Qt is $V"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
sed "s/@VERSION@/$V/g; s/@TAG@/v$PV/g" "$R/recipes/SOURCE.txt" > "$T/SOURCE.txt"
[ -f "$D/out/THIRD-PARTY.txt" ] && cp "$D/out/THIRD-PARTY.txt" "$T/" || python3 "$R/recipes/notices.py" "$SRC" "$T/THIRD-PARTY.txt"
L=!:/resource/qt6/licences
F=()
for f in "$OUT/$ARCH"/Qt6*.dll "$OUT/$ARCH"/qt6_*.dll "$OUT/$ARCH/phestdcxx.dll"; do F+=("$f=!:/sys/bin/$(basename "$f")"); done
[ ${#F[@]} -ge "$(ls "$R/port/defs/$ARCH" | wc -l)" ] || { echo "sis.sh: libraries are missing in $OUT/$ARCH"; exit 1; }
F+=("$OUT/root/resource/qt6/plugins/=!:/resource/qt6/plugins" "$OUT/root/resource/qt6/qml/=!:/resource/qt6/qml")
for f in LGPL-3.0-only GPL-3.0-only GCC-exception-3.1 Apache-2.0 LicenseRef-Phorepoc-Build-Output-Exception-1.0; do F+=("$R/LICENSES/$f.txt=$L/$f.txt"); done
F+=("$R/NOTICE=$L/NOTICE.txt" "$T/THIRD-PARTY.txt=$L/THIRD-PARTY.txt" "$T/SOURCE.txt=$L/SOURCE.txt")
python3 "$R/recipes/sis.py" --uid 0xE7016AF0 --name "Qt 6" --version "$PV" ${SIGN:+--sign "$SIGN"} --out "$S/qt6-$ARCH.sis" "${F[@]}"

F=("$R/LICENSES/AGPL-3.0-only.txt=!:/resource/qt6examples/AGPL-3.0-only.txt" "$T/SOURCE.txt=!:/resource/qt6examples/SOURCE.txt")
for n in qt6widgets qt6quick; do
	F+=("$OUT/$ARCH/$n.exe=!:/sys/bin/$n.exe" "$OUT/root/resource/apps/${n}_loc.rsc=!:/resource/apps/${n}_loc.rsc"
		"$OUT/root/resource/apps/$n.mif=!:/resource/apps/$n.mif"
		"$OUT/root/private/10003a3f/import/apps/${n}_reg.rsc=!:/private/10003a3f/import/apps/${n}_reg.rsc")
done
python3 "$R/recipes/sis.py" --uid 0xE7016AF1 --name "Qt 6 examples" --version "$PV" --depends "0xE7016AF0,$V,Qt 6" ${SIGN:+--sign "$SIGN"} \
	--out "$S/qt6-examples-$ARCH.sis" "${F[@]}"
