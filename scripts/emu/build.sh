#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# build.sh -- (container) test/ui_boot.sh of the bench with the file list of the ROM less the files that come from outside the build tree
# (/out/...: the start-up animation, a guest system), which the volume does not have
set -eu
A=/w/ppa/build/rom/p64work/rom.args; cp -r /b /tmp/b
awk '/^--/{held=$0; next} /=\/out\//{held=""; next} {if (held!="") print held; held=""; print} END{if (held!="") print held}' $A > /tmp/rom.args
sed "s#$A#/tmp/rom.args#" /b/test/ui_boot.sh > /tmp/b/test/ui_boot.sh
python3 /e/pipe.py /tmp/b
# images of this port's own (out/emu/*.dll) instead of the tree's: a system library with a proposal in it
if ls /q/out/emu/*.dll > /dev/null 2>&1; then
	cp -rs /w/ppa/build/arm64img /tmp/img; cp --remove-destination /q/out/emu/* /tmp/img/
	sed -i 's#--images /w/ppa/build/arm64img#--images /tmp/img#' /tmp/b/test/ui_boot.sh
fi
export DISPLAY_INC=${DISPLAY_INC:-/w/ppa/adaptation-a64/os/src/phorepoc-arm/a64/display/lddinc}
bash /tmp/b/test/ui_boot.sh new 1
