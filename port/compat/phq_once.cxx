// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_once.cxx -- pthread_once with one state per control word. The C library's (libpthread, pthread_once.cpp) runs the routine under one
// lock for the whole process: a routine that waits for a thread which uses pthread_once itself never returns (std::async(...).get() does
// just that: call_once joins the thread, and the thread stores its result through call_once). And a routine that throws
// (std::call_once allows it) leaves the lock taken.
#include <errno.h>
#include <pthread.h>
#include <unistd.h>

namespace {
enum { NotDone = PTHREAD_ONCE_INIT, Done = 0x50484f31, Doing = 0x50484f32 };

struct Reset {
    pthread_once_t *word;
    ~Reset() { if (word) __atomic_store_n(word, NotDone, __ATOMIC_RELEASE); }
};
}

#ifndef PHQ_SYSTEM_ONCE
extern "C" int pthread_once(pthread_once_t *control, void (*routine)(void))
{
    if (!control || !routine)
        return EINVAL;
    for (;;) {
        int state = __atomic_load_n(control, __ATOMIC_ACQUIRE);
        if (state == Done)
            return 0;
        if (state == NotDone) {
            if (!__atomic_compare_exchange_n(control, &state, int(Doing), false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
                continue;
            Reset undo = {control};             // an exception: the next caller tries again
            routine();
            undo.word = nullptr;
            __atomic_store_n(control, int(Done), __ATOMIC_RELEASE);
            return 0;
        }
        usleep(500);                            // another thread runs it
    }
}
#endif
