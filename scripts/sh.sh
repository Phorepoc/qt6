#!/usr/bin/env bash
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# sh.sh COMMAND -- one command line with the environment loaded
. /q/scripts/env.sh
eval "$*"
