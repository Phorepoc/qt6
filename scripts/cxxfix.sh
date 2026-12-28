#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# cxxfix.sh -- the documentation and test folders of libstdc++ are not unpacked (disk space); its configure only wants their makefiles
. /q/scripts/env.sh
cd $GCC_SRC/libstdc++-v3 || exit 1
mkdir -p doc/xsl testsuite
: > doc/xsl/customization.xsl.in
printf 'all install clean:\n' > doc/Makefile.in; printf 'all install clean:\n' > testsuite/Makefile.in
grep -oE '"(doc|testsuite)[^"]*"' configure | sort -u
