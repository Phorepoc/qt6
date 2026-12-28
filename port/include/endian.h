// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// endian.h -- glibc's name for what the C library has in <sys/endian.h>
#ifndef PHQ_ENDIAN_H
#define PHQ_ENDIAN_H
#include <sys/endian.h>
#ifndef __BYTE_ORDER
#define __LITTLE_ENDIAN 1234
#define __BIG_ENDIAN 4321
#define __BYTE_ORDER __LITTLE_ENDIAN
#endif
#endif
