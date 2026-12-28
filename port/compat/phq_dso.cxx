// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_dso.cxx -- the handle of an image that the compiler passes to __cxa_atexit; one per image, not exported
extern "C" {
extern void *__dso_handle __attribute__((visibility("hidden")));
void *__dso_handle = &__dso_handle;
}
