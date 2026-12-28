#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# qtbase.sh [configure|TARGET...] -- the cross build of qtbase for 64-bit Phorepoc OS
. /q/scripts/env.sh
bash /q/scripts/sync.sh qtbase || exit 1
B=/qt/qtbase-$ARCH$V; mkdir -p $B; cd $B
SSL=$T/build/tls/openssl-$ARCH	# the system's OpenSSL
# OPENGL=1: OpenGL ES 2 and EGL of the system (tree.sh has the headers in $SYSIMG/gl)
GL="-DFEATURE_opengl=OFF -DINPUT_opengl=no -DFEATURE_egl=OFF"
[ -z "${OPENGL:-}" ] || GL="-DINPUT_opengl=es2 -DFEATURE_egl=ON -DFEATURE_opengles3=OFF"
if [ "${1:-}" = configure ] || [ ! -f build.ninja ]; then
	rm -rf $B/*;
	cmake -G Ninja /qt/src/qtbase -DCMAKE_TOOLCHAIN_FILE=/q/port/cmake/phorepoc-toolchain.cmake -DQT_HOST_PATH=/qt/host \
		-DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/qt/inst-$ARCH$V -DBUILD_SHARED_LIBS=ON \
		-DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_GENERATE_SBOM=OFF -DQT_QMAKE_TARGET_MKSPEC=phorepoc-g++ \
		-DFEATURE_gui=ON -DFEATURE_widgets=ON -DFEATURE_printsupport=OFF $GL -DFEATURE_vulkan=OFF -DFEATURE_xcb=OFF -DFEATURE_xkbcommon=OFF -DFEATURE_linuxfb=OFF -DFEATURE_vnc=OFF -DFEATURE_fontconfig=OFF -DFEATURE_libinput=OFF -DFEATURE_evdev=OFF -DFEATURE_libudev=OFF -DFEATURE_tslib=OFF \
		-DFEATURE_system_freetype=OFF -DFEATURE_system_harfbuzz=OFF -DFEATURE_system_png=OFF -DFEATURE_system_jpeg=OFF -DFEATURE_sessionmanager=OFF -DFEATURE_wayland=OFF -DFEATURE_sql=OFF -DFEATURE_dbus=OFF -DFEATURE_testlib=OFF -DFEATURE_network=ON -DFEATURE_system_proxies=OFF -DFEATURE_libproxy=OFF -DFEATURE_gssapi=OFF -DFEATURE_sspi=OFF -DFEATURE_brotli=OFF \
		-DINPUT_openssl=linked -DFEATURE_openssl_hash=OFF -DOPENSSL_INCLUDE_DIR=$T/build/thirdparty/include/openssl3-$ARCH -DOPENSSL_SSL_LIBRARY=$SSL/libssl.a -DOPENSSL_CRYPTO_LIBRARY=$SSL/libcrypto.a -DFEATURE_xml=OFF -DFEATURE_concurrent=OFF \
		-DFEATURE_process=OFF -DFEATURE_glib=OFF -DFEATURE_icu=OFF -DFEATURE_reduce_relocations=OFF \
		-DFEATURE_system_pcre2=OFF -DFEATURE_system_zlib=OFF -DFEATURE_system_doubleconversion=OFF -DFEATURE_precompile_header=OFF -DBUILD_WITH_PCH=OFF \
		-DFEATURE_separate_debug_info=OFF -DFEATURE_androiddeployqt=OFF -DFEATURE_qmake=OFF ${QTCFG:-} > /q/logs/qtbase-configure-$ARCH$V.log 2>&1
	r=$?; echo "configure $r"; cp config.summary /q/logs/qtbase-$ARCH$V.summary 2>/dev/null
	[ $r = 0 ] || { grep -A12 -m6 "CMake Error\|^ERROR\|Error:" /q/logs/qtbase-configure-$ARCH$V.log; exit $r; }
	[ "${1:-}" = configure ] && exit 0
fi
# (ninja does not know that every image links the runtime)
for d in $B/lib/*.dll $B/bin/*.dll $B/plugins/*/*.dll; do [ -f $d ] && [ $W/rt/libphcompat.a -nt $d ] && rm -f $d; done
ninja -k ${KEEP:-0} -j$JOBS "${@:-all}" > /q/logs/qtbase-build-$ARCH$V.log 2>&1; r=$?
echo "ninja $r; $(grep -c 'error:' /q/logs/qtbase-build-$ARCH$V.log) errors, $(grep -c '^FAILED' /q/logs/qtbase-build-$ARCH$V.log) failed steps"
[ $r = 0 ] || grep -E "error:|undefined reference|p64ld:" /q/logs/qtbase-build-$ARCH$V.log | sed 's#/qt/src/qtbase/##' | sort | uniq -c | sort -rn | cut -c1-230 | head -${SHOW:-50}
[ $r = 0 ] && [ $# = 0 ] && { cmake --install . > /q/logs/qtbase-install-$ARCH$V.log 2>&1; r=$?; ln -sf $B/lib/*.dll.elf $B/lib/*.dll.lp64.def /qt/inst-$ARCH$V/lib/; echo "install $r"; }
exit $r
