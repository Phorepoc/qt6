#!/bin/sh
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# version.sh [TAG] -- the version a build is released under: Qt's own (VERSION) as v6.12.1; v6.12.1-1, v6.12.1-2 ... for another build of the
# same Qt. With TAG: that tag, checked against VERSION. Without: the tag this commit already has, else the next free one.
set -eu
cd "$(dirname "$0")/.."
q=$(cat VERSION)
fits() { echo "$1" | grep -qxE "v$(echo "$q" | sed 's/\./\\./g')(-[1-9][0-9]*)?"; }
if [ -n "${1:-}" ]; then
	fits "$1" || { echo "the tag $1 does not name Qt $q (VERSION): v$q or v$q-N" >&2; exit 1; }
	echo "$1"; exit 0
fi
for t in $(git tag --points-at HEAD); do if fits "$t"; then echo "$t"; exit 0; fi; done
n=0; v=v$q
while git rev-parse -q --verify "refs/tags/$v" > /dev/null; do n=$((n + 1)); v=v$q-$n; done
echo "$v"
