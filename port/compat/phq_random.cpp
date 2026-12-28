// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_random.cpp -- getentropy() on the kernel's random number generator
#include <e32math.h>
#include <e32std.h>
#include <sys/errno.h>

extern "C" int getentropy(void* aBuffer, __SIZE_TYPE__ aLength)
	{
	if (aLength > 256)
		{
		errno = EIO;
		return -1;
		}
	TPtr8 p((TUint8*)aBuffer, (TInt)aLength, (TInt)aLength);
	Math::Random(p);
	return 0;
	}
