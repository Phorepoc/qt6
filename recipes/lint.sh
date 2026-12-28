#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# lint.sh | lint.sh patches DIR -- what lint.yml checks, to run by hand too
#   (nothing)      Python compiles, shell scripts parse, every source file states its licence, one version everywhere
#   patches DIR    Qt's source archives (sources.sh, into DIR) are the ones of sources.lock and the patches apply to them
set -u
cd "$(dirname "$0")/.."; rc=0; V=$(cat VERSION)
if [ "${1:-}" = patches ]; then
	D=$2; bash recipes/sources.sh "$D" || exit 1
	for p in patches/*.patch; do
		m=$(basename "$p" .patch); n=$m-everywhere-src-$V; T=$(mktemp -d)
		grep '^diff --git' "$p" | sed "s#.* b/#$n/#" | sort -u > "$T/files"
		tar -C "$T" -tf "$D/$n.tar.xz" | grep -Fxf "$T/files" > "$T/there"
		tar -C "$T" --strip-components=1 -xf "$D/$n.tar.xz" -T "$T/there"
		if (cd "$T" && GIT_CEILING_DIRECTORIES=$(dirname "$T") git apply --check --whitespace=nowarn "$OLDPWD/$p"); then echo "$m: $(wc -l < "$T/there") files changed, $(($(wc -l < "$T/files") - $(wc -l < "$T/there"))) new"
		else echo "$p does not fit $n"; rc=1; fi
		rm -rf "$T"
	done
	exit $rc
fi
export PYTHONDONTWRITEBYTECODE=1
for f in $(git ls-files '*.py'); do python3 -c 'import sys; compile(open(sys.argv[1], encoding="utf-8").read(), sys.argv[1], "exec")' "$f" || rc=1; done
for f in $(git ls-files '*.sh'); do bash -n "$f" || rc=1; done
for f in $(git ls-files '*.c' '*.cc' '*.cxx' '*.cpp' '*.h' '*.py' '*.sh' '*.cmake' '*.qml' '*.S' '*.ps1' '*.yml'); do
	head -c 4000 "$f" | grep -qiE 'SPDX-License-Identifier|copyright' || { echo "no licence line: $f"; rc=1; }
done
[ "$(grep -c -- "-everywhere-src-$V.tar.xz\$" recipes/sources.lock)" = 4 ] || { echo "recipes/sources.lock is not for Qt $V"; rc=1; }
sh recipes/version.sh > /dev/null || rc=1
[ $rc = 0 ] && echo "lint: clean, Qt $V"
exit $rc
