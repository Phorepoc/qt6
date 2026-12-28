#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# local.sh [OUTDIR] -- (container) the packages from what is built in out/, into out/sis or OUTDIR. SIGN=1: self-signed
. /q/scripts/env.sh
set -e
D=${1:-/q/out/sis}
[ -z "${SIGN:-}" ] || export SIGN=/qt/dev-cert
bash /q/recipes/sis.sh
mkdir -p "$D"; mv "$PHOREPOC_BUILD"/sis/qt6-*"$ARCH".sis "$D"/
ls -la "$D"
