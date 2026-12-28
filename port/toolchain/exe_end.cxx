// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// exe_end.cxx -- in every program: exit() destroys the static objects of the program and its libraries. The function that the C library
// calls for that has to be in the program: a library can be gone by then. Registered before main(), so what main() gives to atexit() runs
// earlier. A program without C++ of its own that loads such a library sees its objects destroyed when it closes the library.
#include <stdlib.h>

extern "C" void __cxa_finalize(void *);
static void phq_exit() { __cxa_finalize(nullptr); }
__attribute__((constructor(101))) static void phq_exit_start() { atexit(phq_exit); }
