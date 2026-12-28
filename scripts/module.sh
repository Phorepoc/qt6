#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# module.sh MODULE [configure|TARGET...] -- the cross build of another Qt module (qtsvg, qtdeclarative) against the installed qtbase
. /q/scripts/env.sh
M=$1; shift
bash /q/scripts/sync.sh $M || exit 1
I=/qt/inst-$ARCH$V; B=/qt/$M-$ARCH$V; mkdir -p $B; cd $B
L=/q/logs/$M-$ARCH$V
if [ "${1:-}" = configure ] || [ ! -f build.ninja ]; then
	rm -rf $B/*
	O=; [ $M = qtdeclarative ] && O="-DFEATURE_qml_jit=OFF -DFEATURE_qml_debug=OFF -DFEATURE_qml_profiler=OFF -DFEATURE_qml_preview=OFF -DFEATURE_quick_designer=OFF $(printf -- "-DFEATURE_quickcontrols2_%s=OFF " fusion imagine material universal fluentwinui3)"
	cmake -G Ninja /qt/src/$M -DCMAKE_TOOLCHAIN_FILE=/q/port/cmake/phorepoc-toolchain.cmake -DQT_HOST_PATH=/qt/host \
		-DCMAKE_PREFIX_PATH=$I -DQt6_DIR=$I/lib/cmake/Qt6 -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$I -DBUILD_SHARED_LIBS=ON \
		-DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_GENERATE_SBOM=OFF -DQT_QMAKE_TARGET_MKSPEC=phorepoc-g++ -DFEATURE_precompile_header=OFF -DBUILD_WITH_PCH=OFF -DCMAKE_NO_SYSTEM_FROM_IMPORTED=ON $O ${QTCFG:-} > $L-configure.log 2>&1
	r=$?; echo "configure $r"; cp config.summary $L.summary 2>/dev/null
	[ $r = 0 ] || { grep -A12 -m6 "CMake Error\|^ERROR\|Error:" $L-configure.log; exit $r; }
	[ "${1:-}" = configure ] && exit 0
fi
for d in $B/lib/*.dll $B/plugins/*/*.dll; do [ -f $d ] && [ $W/rt/libphcompat.a -nt $d ] && rm -f $d; done
ninja -k ${KEEP:-0} -j$JOBS "${@:-all}" > $L-build.log 2>&1; r=$?
echo "ninja $r; $(grep -c 'error:' $L-build.log) errors, $(grep -c '^FAILED' $L-build.log) failed steps"
[ $r = 0 ] || { grep -E "error:|undefined reference|p64ld:|ninja: error" $L-build.log | sed "s#/qt/src/$M/##" | sort | uniq -c | sort -rn | cut -c1-230 | head -${SHOW:-50}; exit $r; }
[ $# = 0 ] || exit 0		# single targets: nothing to install, qtest.sh takes the build folder
cmake --install . > $L-install.log 2>&1; r=$?; ln -sf $B/lib/*.dll.elf $B/lib/*.dll.lp64.def $I/lib/; echo "install $r"
