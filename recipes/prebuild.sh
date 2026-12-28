#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# prebuild.sh -- the pdk's package.yml runs it in the toolchain container before sis.sh: the whole build of Qt from its sources, for
# PHOREPOC_ARCH. The scripts of scripts/ know fixed places; here they are links to what the workflow has. Needs the link files of the
# system's libraries (build/<arch>img/*.dll.elf and .lp64.def), its C++ library archives (build/ehrt-<arch>) and its OpenSSL
# (build/tls/openssl-<arch>) in the core layer the build starts from. NOT RUN YET: the packages so far were made on a PC with
# recipes/local.sh, from the same scripts.
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); B=$PHOREPOC_BUILD; export ARCH=${PHOREPOC_ARCH:?}
SUDO=; [ "$(id -u)" = 0 ] || SUDO=sudo
for f in "$B/${ARCH}img/avkon.dll.elf" "$B/ehrt-$ARCH/libsupc++.a" "$B/tls/openssl-$ARCH/libssl.a"; do
	[ -f "$f" ] || { echo "prebuild.sh: $f is missing: the core layer has to keep it"; exit 1; }
done
$SUDO apt-get update -qq
$SUDO apt-get install -y -qq --no-install-recommends cmake ninja-build gcc-13-plugin-dev libgmp-dev git
mkdir -p "$B/qt6" "$R/logs" "$R/out"
W=$(mktemp -d); ln -s "$PHOREPOC_PDK" "$W/pdk"; ln -s "$PHOREPOC_CORE" "$W/core"; ln -s "$B" "$W/build"
$SUDO ln -sfn "$R" /q; $SUDO ln -sfn "$B/qt6" /qt; $SUDO ln -sfn "$(dirname "$R")/cxxrt" /cxxrt
export T=$W JOBS=${JOBS:-$(nproc)} MAXVOL=60000
cd "$R"
bash scripts/fetch.sh qtbase qtsvg qtshadertools qtdeclarative
V=$(cat VERSION)
for m in qtbase qtsvg qtshadertools qtdeclarative; do	# presync.sh
	{ git -C "src/$m" diff --name-only "v$V"; git -C "src/$m" ls-files -o --exclude-standard; } | sort -u > "src/.$m.changed"
done
bash scripts/tree.sh
bash scripts/cxx.sh
bash scripts/host.sh
bash scripts/qtbase.sh
bash scripts/module.sh qtsvg
bash scripts/host.sh qtshadertools
bash scripts/host.sh qtdeclarative
bash scripts/module.sh qtdeclarative Quick
bash scripts/module.sh qtdeclarative qtquick2plugin quickwindow QuickTemplates2 qtquicktemplates2plugin QuickLayouts qquicklayoutsplugin \
	QuickControls2 qtquickcontrols2plugin qtquickcontrols2implplugin QuickControls2Basic qtquickcontrols2basicstyleplugin qtquickcontrols2basicstyleimplplugin
bash scripts/qtest.sh qt6widgets "Qt Widgets"
bash scripts/qtest.sh qt6quick "Qt Quick"
