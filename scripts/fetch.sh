#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# fetch.sh [MODULE...] -- the source of qtbase (or MODULE...) of the version in VERSION, shallow, without tests and examples; the upstream commit stays as tag, the port is
# the branch "phorepoc" on top of it, made from patches/MODULE.patch. Runs on the PC.
set -eu
cd "$(dirname "$0")/.."
V=$(cat VERSION)
for m in "${@:-qtbase}"; do
	[ -d src/$m/.git ] && { echo "$m is there"; continue; }
	git -c core.autocrlf=false clone -q --depth 1 --no-checkout -b "v$V" https://code.qt.io/qt/$m.git src/$m
	cd src/$m
	git config core.autocrlf false; git config core.symlinks false; git config core.longpaths true; git config core.fileMode false
	git sparse-checkout init --no-cone
	printf '/*\n!/tests/*\n/tests/CMakeLists.txt\n!/examples/*\n/examples/CMakeLists.txt\n!/dist/*\n' > .git/info/sparse-checkout
	git checkout -q -b phorepoc "v$V"
	[ -f ../../patches/$m.patch ] && git apply --index ../../patches/$m.patch && git commit -q -m "feat: Phorepoc OS"
	cd ../..
	echo "$m $(git -C src/$m rev-parse HEAD)"
done
du -sh src/*
