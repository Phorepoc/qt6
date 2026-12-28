#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# sources.sh DIR [lock] -- Qt's own source archives of the version in VERSION, unchanged, into DIR, checked against recipes/sources.lock
# (what is there with the right checksum stays). The build unpacks them (prebuild.sh) and the release has them (release.yml), so both are the
# same files. "lock" writes sources.lock for a new version, from the checksums that download.qt.io gives for the archives.
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); D=${1:?a folder}; V=$(cat "$R/VERSION"); L=$R/recipes/sources.lock
U=https://download.qt.io/archive/qt/${V%.*}/$V/submodules
mkdir -p "$D"
get() { curl -fsSL --retry 5 --retry-all-errors -o "$1" "$2"; }
if [ "${2:-}" = lock ]; then
	for m in qtbase qtsvg qtdeclarative qtshadertools; do
		f=$m-everywhere-src-$V.tar.xz; get "$D/$f.sha256" "$U/$f.sha256"
		awk -v f="$f" '{ print $1 "  " f }' "$D/$f.sha256"; rm "$D/$f.sha256"
	done > "$L"
fi
[ "$(grep -c -- "-everywhere-src-$V.tar.xz\$" "$L")" = 4 ] || { echo "sources.sh: sources.lock is not for Qt $V: run sources.sh $D lock"; exit 1; }
while read -r sum f; do
	echo "$sum  $D/$f" | sha256sum -c --status 2> /dev/null || { get "$D/$f.part" "$U/$f"; mv "$D/$f.part" "$D/$f"; }
	echo "$sum  $D/$f" | sha256sum -c
done < "$L"
