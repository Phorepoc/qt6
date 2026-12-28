#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# host.sh [qtbase|qtshadertools|qtdeclarative] [configure] -- the host builds of the same Qt (static, release): moc, rcc, uic of qtbase;
# qsb of qtshadertools (it needs QtGui of the host); qmltyperegistrar, qmlcachegen and so on of qtdeclarative (without Quick)
. /q/scripts/env.sh
M=${1:-qtbase}
bash /q/scripts/sync.sh $M || exit 1
B=/qt/host-build; [ $M = qtbase ] || B=/qt/host-build-$M
mkdir -p $B; cd $B
if [ ! -f build.ninja ] || [ "${2:-}" = configure ]; then
	if [ $M = qtbase ]; then
		O="-DFEATURE_gui=ON -DFEATURE_widgets=OFF -DFEATURE_printsupport=OFF -DFEATURE_opengl=OFF -DINPUT_opengl=no -DFEATURE_vulkan=OFF -DFEATURE_egl=OFF -DFEATURE_xcb=OFF -DFEATURE_xkbcommon=OFF -DFEATURE_linuxfb=OFF -DFEATURE_vnc=OFF
			-DFEATURE_fontconfig=OFF -DFEATURE_libinput=OFF -DFEATURE_evdev=OFF -DFEATURE_libudev=OFF -DFEATURE_tslib=OFF -DFEATURE_wayland=OFF -DFEATURE_system_freetype=OFF -DFEATURE_system_harfbuzz=OFF -DFEATURE_system_png=OFF -DFEATURE_system_jpeg=OFF
			-DFEATURE_sql=OFF -DFEATURE_dbus=OFF -DFEATURE_testlib=OFF -DFEATURE_glib=OFF -DFEATURE_icu=OFF -DFEATURE_system_pcre2=OFF -DFEATURE_system_zlib=OFF -DFEATURE_system_doubleconversion=OFF -DFEATURE_openssl=OFF -DFEATURE_brotli=OFF"
	else
		O="-DCMAKE_PREFIX_PATH=/qt/host -DCMAKE_DISABLE_FIND_PACKAGE_Qt6ShaderToolsTools=ON -DCMAKE_DISABLE_FIND_PACKAGE_Qt6ShaderTools=ON"
	fi
	cmake -G Ninja /qt/src/$M -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/qt/host -DBUILD_SHARED_LIBS=OFF -DQT_BUILD_TESTS=OFF \
		-DQT_BUILD_EXAMPLES=OFF -DQT_GENERATE_SBOM=OFF -DFEATURE_precompile_header=OFF -DBUILD_WITH_PCH=OFF $O > /q/logs/host-$M-configure.log 2>&1 \
		|| { grep -A12 -m4 "CMake Error\|^ERROR" /q/logs/host-$M-configure.log; exit 1; }
fi
time ninja -j$JOBS > /q/logs/host-$M-build.log 2>&1; rc=$?; echo "ninja $rc"; [ $rc = 0 ] || { grep -m5 -A5 "error" /q/logs/host-$M-build.log; exit $rc; }
cmake --install . > /q/logs/host-$M-install.log 2>&1; echo "install $?"
ls /qt/host/bin /qt/host/libexec | tr '\n' ' '; du -sh /qt/host $B; df -h /qt | tail -1
