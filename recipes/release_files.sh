#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# release_files.sh OUT NOTES VERSION -- adds to the packages in OUT what SOURCE.txt in them promises: Qt's source archives, unchanged, the
# patches, and one SHA256SUMS over all of it; and the paragraph about them to the release notes
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); O=$1; N=$2; PV=${3#v}; V=$(cat "$R/VERSION")
for a in arm64 x64; do for p in qt6 qt6-examples; do [ -s "$O/$p-$a.sis" ] || { echo "$O/$p-$a.sis is missing"; exit 1; }; done; done
bash "$R/recipes/sources.sh" "$O"
tar -C "$R" --sort=name --owner=0 --group=0 --numeric-owner --mtime="@$(git -C "$R" log -1 --format=%ct)" -cJf "$O/phorepoc-qt6-$PV-patches.tar.xz" patches UPSTREAM.md VERSION
(cd "$O" && rm -f SHA256SUMS && sha256sum -- * > SHA256SUMS && cat SHA256SUMS)
{
	echo "Qt $V for 64-bit Phorepoc OS (arm64 and x64), software rendering. \`qt6-<arch>.sis\` has the libraries, once for all programs; \`qt6-examples-<arch>.sis\` has two example programs and needs it."
	echo
	echo "Qt is used under the GNU Lesser General Public License, version 3. Its source archives are attached unchanged, as The Qt Company publishes them, with the changes for Phorepoc OS as patches; the scripts that build both are in this repository at this tag. README.md says how to build and install a changed Qt."
	echo
	cat "$N"
} > "$N.new"
mv "$N.new" "$N"
