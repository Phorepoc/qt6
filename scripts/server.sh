#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# server.sh SECONDS -- (on the PC) the servers for qtnettest, on 127.0.0.1 only; the VM reaches them as 10.0.2.2. Ends by itself.
. "$(dirname "$0")/local.sh"
drun "${1:-3600}" qt6-server --memory 256m --cpus 1 -p 127.0.0.1:18080:18080 -p 127.0.0.1:18443:18443 -p 127.0.0.1:18007:18007 -p 127.0.0.1:18007:18007/udp \
	-v "$QW:/q" "$IMAGE" timeout "${1:-3600}" python3 /q/scripts/server.py
