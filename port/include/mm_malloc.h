// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// mm_malloc.h -- in front of the compiler's (<xmmintrin.h> includes it), which declares posix_memalign for itself. The heap has no aligned
// allocation: the block's own address is kept in the word before the aligned one.
#ifndef PHQ_MM_MALLOC_H
#define PHQ_MM_MALLOC_H
#include <stdlib.h>

#ifdef PHQ_SYSTEM_MEMALIGN
// (the compiler's own header declares posix_memalign with another exception specification than <stdlib.h>)
static __inline void *_mm_malloc(size_t size, size_t align)
{
    void *p;
    if (align < sizeof(void *))
        align = sizeof(void *);
    return posix_memalign(&p, align, size) == 0 ? p : 0;
}

static __inline void _mm_free(void *p)
{
    free(p);
}
#else

static __inline void *_mm_malloc(size_t size, size_t align)
{
    char *raw, *p;
    if (align < sizeof(void *))
        align = sizeof(void *);
    raw = (char *)malloc(size + align + sizeof(void *));
    if (!raw)
        return 0;
    p = (char *)(((__UINTPTR_TYPE__)raw + sizeof(void *) + align - 1) & ~(__UINTPTR_TYPE__)(align - 1));
    ((void **)p)[-1] = raw;
    return p;
}

static __inline void _mm_free(void *p)
{
    if (p)
        free(((void **)p)[-1]);
}
#endif
#endif
