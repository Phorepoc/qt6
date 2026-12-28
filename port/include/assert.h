// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// assert.h -- the C library's, with the static_assert macro of C11 (its header is older). No include guard: <assert.h> may come twice.
#include_next <assert.h>
#if !defined __cplusplus && !defined static_assert && (!defined __STDC_VERSION__ || __STDC_VERSION__ < 202311L)
#define static_assert _Static_assert
#endif
