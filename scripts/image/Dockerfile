# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# docker build -t qt6-build scripts/image -- ghcr.io/phorepoc/arm (GCC 13.3 for x86-64 and arm64) and what the port needs beside it
FROM ghcr.io/phorepoc/arm:latest
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends cmake ninja-build gcc-13-plugin-dev libgmp-dev && rm -rf /var/lib/apt/lists/*
