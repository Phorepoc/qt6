#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# sync.sh -- bring the source (/q/src/MODULE) into the work volume. The first time everything, later the files that differ from
# the upstream tag (src/.MODULE.changed, written by presync.sh on the PC) and those that differed the last time.
set -eu
M=${1:-qtbase}; S=/q/src/$M; D=/qt/src/$M
mkdir -p "$D"
if [ ! -f /qt/src/.$M.ok ] || [ -n "${FULL:-}" ]; then
	tar -C "$S" --exclude=./.git -cf - . | tar -C "$D" -xf -
	: > /qt/src/.$M.last; touch /qt/src/.$M.ok
fi
n=0
while read -r f; do
	[ -n "$f" ] || continue
	[ -f "$S/$f" ] || { rm -f "$D/$f"; continue; }
	cmp -s "$S/$f" "$D/$f" || { mkdir -p "$(dirname "$D/$f")"; cp "$S/$f" "$D/$f"; n=$((n + 1)); }
done < <(sort -u /q/src/.$M.changed /qt/src/.$M.last)
cp /q/src/.$M.changed /qt/src/.$M.last
echo "sync $M: $n files"
