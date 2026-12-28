#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# native.sh -c FILE -o FILE [FLAGS] -- compile native C++ that uses the application framework (the middleware header directories)
. /q/scripts/env.sh
I=$PHOREPOC_BUILD/lp64-view-$ARCH/inc; E=$PHOREPOC_BUILD/epoc32/include
exec $W/bin/sym-g++ -I$I/mw -I$I/platform/mw -I$I/platform -I$I/app -I$I/platform/app -I$E -I$E/mw -I$E/platform/mw -idirafter $T/build/casefix -idirafter $PHOREPOC_CORE/os/inc "$@"
