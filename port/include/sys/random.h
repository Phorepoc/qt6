// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// sys/random.h -- the C library has none, and no /dev/urandom. port/compat/phq_random.cpp: the kernel's generator.
#ifndef PHQ_SYS_RANDOM_H
#define PHQ_SYS_RANDOM_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
int getentropy(void *buffer, size_t length);                // at most 256 bytes, as everywhere; 0, or -1 with EIO
#ifdef __cplusplus
}
#endif
#endif
