#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# in.sh SECONDS NAME SCRIPT ARGS... -- run a script of scripts/ in the build container (on the PC). ARCH, JOBS, MEM: architecture, limits
. "$(dirname "$0")/local.sh"
S=$1; N=$2; shift 2
: "${SYSTEM_TREE:?set it in scripts/local.env, see README.md}" "${CXXRT:?set it in scripts/local.env, see README.md}"
drun "$S" "qt6-$N" --memory "${MEM:-6g}" --cpus "${JOBS:-4}" -v "$VOLUME:/qt" -v "$QW:/q" -v "$SYSTEM_TREE:/w:ro" -v "$CXXRT:/cxxrt:ro" \
	-e ARCH="${ARCH:-x64}" -e JOBS="${JOBS:-4}" -e T="$TREE" ${ENVS:-} "$IMAGE" timeout "$S" bash /q/scripts/"$@"
