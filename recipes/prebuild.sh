#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# prebuild.sh -- the pdk's package.yml runs it in the toolchain container before sis.sh: the whole build of Qt from its own source archives
# (sources.sh), for PHOREPOC_ARCH. The scripts of scripts/ know fixed places:
#   /q       a copy of this repository in $PHOREPOC_BUILD/qt6/q (the checkouts are read only there); q/out has the results, and sis.sh, which
#            runs in another container, takes them from there
#   /qt      the sources and build trees: a directory of this container, gone with it (Qt's build refuses a path with links)
#   /cxxrt   a link to the checkout of Phorepoc/cxxrt
# From the core layer it needs the link files of the system's libraries (<arch>img/*.dll.elf and .lp64.def), its C++ library archives
# (ehrt-<arch>) and the exported headers; OpenSSL is made by the recipes of Phorepoc/tls, the same way as for an image.
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); B=$PHOREPOC_BUILD; export ARCH=${PHOREPOC_ARCH:?}
SUDO=; [ "$(id -u)" = 0 ] || SUDO=sudo
step() { echo "== $* ($((SECONDS / 60)) min, $(df --output=avail -BM "$B" | tail -1 | tr -d ' ') free)"; }
# the checkout that has a file (package.yml mounts them as /adapt/0, /adapt/1 ...)
with() { local r; for r in ${PHOREPOC_ADAPTATIONS//:/ } "$R"/../*; do [ -f "$r/$1" ] && { (cd "$r" && pwd); return; }; done; echo "prebuild.sh: no checkout with $1" >&2; exit 1; }
CXXRT=$(with os/src/cxxrt/compat/phposix.c); TLS=$(with recipes/build_openssl.sh)
for f in "$B/${ARCH}img/avkon.dll.elf" "$B/${ARCH}img/avkon.dll.lp64.def" "$B/ehrt-$ARCH/libsupc++.a" "$B/ehrt-$ARCH/libgcc_eh.a" "$B/epoc32/include/e32std.h"; do
	[ -f "$f" ] || { echo "prebuild.sh: $f is missing: the core layer has to have it"; exit 1; }
done

step tools
$SUDO apt-get update -qq
$SUDO apt-get install -y -qq --no-install-recommends cmake ninja-build gcc-13-plugin-dev libgmp-dev > /dev/null
step OpenSSL
[ -f "$B/tls/openssl-$ARCH/libssl.a" ] || (cd "$TLS" && bash recipes/fetch_openssl.sh && bash recipes/build_openssl.sh --lp64) > "$B/qt6-openssl.log" 2>&1 \
	|| { tail -20 "$B/qt6-openssl.log"; exit 1; }

step sources
Q=$B/qt6/q; mkdir -p "$Q"; $SUDO mkdir -p /qt/src; [ -z "$SUDO" ] || $SUDO chown "$(id -u)" /qt /qt/src
tar -C "$R" --exclude=./.git --exclude=./src --exclude=./out --exclude=./dl --exclude=./logs --exclude=./vm --exclude=./ref --exclude=./shots -cf - . | tar -C "$Q" -xf -
mkdir -p "$Q/logs" "$Q/out" "$Q/dl"
V=$(cat "$R/VERSION")
bash "$Q/recipes/sources.sh" "$Q/dl/qt"
for m in qtbase qtsvg qtshadertools qtdeclarative; do
	d=/qt/src/$m; n=$m-everywhere-src-$V
	[ ! -f "/qt/src/.$m.ok" ] || continue
	mkdir -p "$d"
	tar -C "$d" --strip-components=1 --anchored --exclude="$n/tests/*" --exclude="$n/examples/*" --exclude="$n/dist/*" -xf "$Q/dl/qt/$n.tar.xz"
	for t in tests examples; do tar -C "$d" --strip-components=1 -xf "$Q/dl/qt/$n.tar.xz" "$n/$t/CMakeLists.txt" 2> /dev/null || true; done
	if [ -f "$Q/patches/$m.patch" ]; then (cd "$d" && GIT_CEILING_DIRECTORIES=/qt/src git apply "$Q/patches/$m.patch"); fi
	: > "/qt/src/.$m.changed"; : > "/qt/src/.$m.last"; touch "/qt/src/.$m.ok"	# sync.sh: nothing to copy, /q/src is /qt/src
done
ln -sfn "/qt/src" "$Q/src"
$SUDO ln -sfn "$Q" /q; $SUDO ln -sfn "$CXXRT" /cxxrt
W=/qt/tree; mkdir -p $W; ln -sfn "$PHOREPOC_PDK" $W/pdk; ln -sfn "$PHOREPOC_CORE" $W/core; ln -sfn "$B" $W/build	# (the build files keep these paths)
export T=$W SYMBIAN_SRC=$PHOREPOC_SYMBIAN JOBS=${JOBS:-$(nproc)} MAXVOL=${MAXVOL:-60000} MINFREE=${MINFREE:-1000}
cd "$Q"
set -o pipefail
step "the system's link files and headers"; bash scripts/tree.sh | tail -3
step "libstdc++"; bash scripts/cxx.sh | tail -5
step runtime; bash scripts/rt.sh | tail -3
step "host tools"; bash scripts/host.sh
step qtbase; bash scripts/qtbase.sh
step qtsvg; bash scripts/module.sh qtsvg
step "host tools for shaders and QML"; bash scripts/host.sh qtshadertools; bash scripts/host.sh qtdeclarative
step qtdeclarative
bash scripts/module.sh qtdeclarative Quick
bash scripts/module.sh qtdeclarative qtquick2plugin quickwindow QuickTemplates2 qtquicktemplates2plugin QuickLayouts qquicklayoutsplugin \
	QuickControls2 qtquickcontrols2plugin qtquickcontrols2implplugin QuickControls2Basic qtquickcontrols2basicstyleplugin qtquickcontrols2basicstyleimplplugin
step examples
bash scripts/qtest.sh qt6widgets "Qt Widgets" | tail -3
bash scripts/qtest.sh qt6quick "Qt Quick" | tail -3
python3 recipes/notices.py src out/THIRD-PARTY.txt
step done
du -sm /qt "$B/qt6"
