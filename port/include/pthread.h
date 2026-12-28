// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// pthread.h -- the C library's, with what it lacks of POSIX.
#include_next <pthread.h>
#ifndef PHQ_PTHREAD_H
#define PHQ_PTHREAD_H
#include <errno.h>
#include <sched.h>

// The library has no pthread_cancel, so a cleanup handler runs in pthread_cleanup_pop(1) only (pthread_exit() does not run it).
#define pthread_cleanup_push(fn, arg) { void (*phq_cleanup_fn)(void *) = (fn); void *phq_cleanup_arg = (arg);
#define pthread_cleanup_pop(run) if (run) phq_cleanup_fn(phq_cleanup_arg); }

// The library always takes the priority of the attributes ("explicit"); "inherit" = put the caller's there.
#define PTHREAD_INHERIT_SCHED 1
#define PTHREAD_EXPLICIT_SCHED 2
static __inline int pthread_attr_setinheritsched(pthread_attr_t *a, int how)
{
    int policy, r;
    struct sched_param p;
    if (how == PTHREAD_EXPLICIT_SCHED)
        return 0;
    if (how != PTHREAD_INHERIT_SCHED)
        return EINVAL;
    r = pthread_getschedparam(pthread_self(), &policy, &p);
    if (!r)
        r = pthread_attr_setschedpolicy(a, policy);
    return r ? r : pthread_attr_setschedparam(a, &p);
}

// The library's default stack is 8 KiB. Code from other systems expects more: Qt's raster engine alone keeps several buffers of 2048 pixels
// there. So a thread that is made with attributes gets 256 KiB unless it asks for another size.
#ifndef _POSIX_THREAD_ATTR_STACKSIZE
#define _POSIX_THREAD_ATTR_STACKSIZE 200112L
#endif
static __inline int phq_pthread_attr_init(pthread_attr_t *a)
{
    const int r = pthread_attr_init(a);
    return r ? r : pthread_attr_setstacksize(a, 256 * 1024);
}
#define pthread_attr_init(a) phq_pthread_attr_init(a)
#endif
