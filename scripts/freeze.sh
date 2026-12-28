#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# freeze.sh IMAGE... -- keep the ordinals of an image (Qt6Core.dll, phestdcxx.dll): its grown export list becomes port/defs/ARCH/IMAGE.def
# p64ld.py keeps these lines in their order for ever and appends new names behind them.
. /q/scripts/env.sh
mkdir -p /q/port/defs/$ARCH
for n in "$@"; do
	s=$(ls $IMG/$n.lp64.def /qt/{qtbase,qtsvg,qtdeclarative}-$ARCH/lib/$n.lp64.def 2>/dev/null | head -1)
	[ -n "$s" ] || { echo "$n: no export list"; exit 1; }
	o=/q/port/defs/$ARCH/$n.def
	if [ -f $o ]; then	# only growth is allowed
		head -$(wc -l < $o) $s | cmp - $o || { echo "$n: the frozen part differs"; exit 1; }
	fi
	cp $s $o; echo "$n: $(wc -l < $o) frozen, $(grep -c "^-" $o) missing"
done
