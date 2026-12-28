// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// sys/socket.h -- the C library's. It has the number of AF_LINK, but no <net/if_dl.h>, whose presence programs conclude from it.
#include_next <sys/socket.h>
#undef AF_LINK
