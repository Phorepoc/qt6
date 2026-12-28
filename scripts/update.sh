#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# update.sh check|apply REF -- another version of Qt, on the PC; REF is a tag (v6.12.2) or a branch of the Qt Project (6.12). UPSTREAM.md has
# the whole way.
#   check   changes nothing in src/: how many hunks of patches/*.patch apply to REF as they are, and which files a three-way merge leaves
#           with conflicts
#   apply   REF has to be a tag. Merges the changes into it: a commit on the tag, branch "phorepoc" of src/MODULE (the old one stays as
#           phorepoc-OLDVERSION), then VERSION and patches/ follow. When any module has conflicts, nothing is changed
set -u
cd "$(dirname "$0")/.." || exit 1
Q=$(pwd); OLD=$(cat VERSION)
MODE=${1:?check or apply}; REF=${2:?a tag or a branch of Qt}
[ "$MODE" = check ] || [ "$MODE" = apply ] || { echo "check or apply"; exit 2; }
[ "$MODE" = check ] || [ "${REF#v}" != "$REF" ] || { echo "apply wants a tag"; exit 2; }
[ "$MODE" = check ] || bash scripts/update.sh check "$REF" || { echo "nothing changed"; exit 1; }
MODS=$(cd src && ls -d qt* | while read -r m; do [ -d "$m/.git" ] && echo "$m"; done)
bad=0; T=$(mktemp -d "$Q/vm/update.XXXXXX"); trap 'rm -rf "$T"' EXIT
for m in $MODS; do
	cd "$Q/src/$m" || exit 1
	if git rev-parse -q --verify "refs/tags/$REF" > /dev/null; then new=$REF; else
		spec=refs/heads/$REF:refs/upstream/$REF; new=refs/upstream/$REF
		[ "${REF#v}" != "$REF" ] && { spec=refs/tags/$REF:refs/tags/$REF; new=$REF; }
		git fetch -q --depth 1 --no-tags origin "+$spec" || { echo "$m: no $REF"; bad=1; continue; }
	fi
	p=$Q/patches/$m.patch
	if [ ! -f "$p" ]; then echo "$m: no patch"; else
		# as patches: into a folder that has only the files concerned
		W=$T/$m; mkdir -p "$W"
		git diff --name-only --diff-filter=M "v$OLD" phorepoc | while read -r f; do
			mkdir -p "$W/$(dirname "$f")"; git show "$new:$f" > "$W/$f" 2> /dev/null || { rm -f "$W/$f"; echo "$m: $f is gone"; }
		done
		(cd "$W" && GIT_CEILING_DIRECTORIES=$T git apply --reject --whitespace=nowarn -p1 "$p" > "$T/$m.log" 2>&1)
		all=$(grep -c '^@@ ' "$p"); rej=$(find "$W" -name '*.rej' -exec cat {} + | grep -c '^@@ ')
		echo "$m: $all hunks in $(grep -c '^diff ' "$p") files, $rej do not apply as they are"
		find "$W" -name '*.rej' | sed "s#$W/#    #; s#\.rej##"
	fi
	# as a merge, which also follows moved lines
	out=$(git merge-tree --write-tree --name-only --messages --merge-base="v$OLD" "$new" phorepoc); r=$?
	tree=$(echo "$out" | head -1)
	if [ $r != 0 ]; then
		bad=1; echo "$m: merge with conflicts:"; echo "$out" | sed -n '2,/^$/p' | sed 's/^/    /' | grep '[^ ]'
		continue
	fi
	echo "$m: merge without conflicts"
	[ "$MODE" = apply ] || continue
	c=$(git commit-tree "$tree" -p "$new^{commit}" -m "feat: Phorepoc OS") || { bad=1; continue; }
	git branch -f "phorepoc-$OLD" phorepoc && git checkout -q --detach && git branch -f phorepoc "$c" && git checkout -q phorepoc || { bad=1; continue; }
	[ "$(git rev-parse "$new^{tree}")" = "$tree" ] || git diff "$new" phorepoc > "$p"
done
cd "$Q" || exit 1
[ "$MODE" = check ] && exit $bad
if [ $bad = 0 ]; then echo "${REF#v}" > VERSION; echo "VERSION is ${REF#v}"; else echo "VERSION stays $OLD: not all modules are through"; fi
exit $bad
