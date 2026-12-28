#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# presync.sh [MODULE] -- (on the PC) before sync.sh: the list of files that differ from the upstream tag (committed or not, new ones too)
. "$(dirname "$0")/local.sh"
M=${1:-qtbase}; cd "$Q/src/$M" || exit 2
{ git diff --name-only "v$(cat "$Q/VERSION")"; git ls-files -o --exclude-standard; } | sort -u > ../.$M.changed
wc -l < ../.$M.changed
