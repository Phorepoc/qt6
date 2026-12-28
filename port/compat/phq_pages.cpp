// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_pages.cpp -- a range of addresses whose memory comes and goes in pages: what other systems do with mmap(), mprotect() and
// madvise(), here a disconnected chunk of the process. Also where the stack of the calling thread is.
#include <e32std.h>
#include <e32std_private.h>
#include <e32hal.h>
#include <e32atomics.h>

namespace
	{
	struct TRange { TRange* iNext; RChunk iChunk; };
	TRange* gRanges = 0;
	RFastLock gLock;
	TInt gState = 0;									// 0 = no lock yet, 1 = being made, 2 = there

	void Lock()
		{
		if (__e32_atomic_load_acq32(&gState) != 2)
			{
			TUint32 none = 0;
			if (__e32_atomic_cas_ord32(&gState, &none, 1))
				{
				if (gLock.CreateLocal() != KErrNone)
					User::Panic(_L("phq_pages"), KErrNoMemory);
				__e32_atomic_store_rel32(&gState, 2);
				}
			else
				while (__e32_atomic_load_acq32(&gState) != 2)
					User::After(1000);
			}
		gLock.Wait();
		}

	TRange** Find(const void* aAt)						// with the lock
		{
		for (TRange** p = &gRanges; *p; p = &(*p)->iNext)
			if ((const TUint8*)aAt >= (*p)->iChunk.Base() && (const TUint8*)aAt < (*p)->iChunk.Base() + (*p)->iChunk.MaxSize())
				return p;
		return 0;
		}
	}

extern "C" void* phq_pages_reserve(__SIZE_TYPE__ aSize)
	{
	if (aSize == 0 || aSize > KMaxTInt)
		return 0;
	TRange* r = new TRange;
	if (!r)
		return 0;
	TChunkCreateInfo i;
	i.SetDisconnected(0, 0, (TInt)aSize);
	i.SetClearByte(0);									// (the default is 3)
	if (r->iChunk.Create(i) != KErrNone)
		{
		delete r;
		return 0;
		}
	Lock();
	r->iNext = gRanges;
	gRanges = r;
	gLock.Signal();
	return r->iChunk.Base();
	}

extern "C" int phq_pages_commit(void* aAt, __SIZE_TYPE__ aSize)
	{
	Lock();
	TRange** r = Find(aAt);
	const TInt e = r ? (*r)->iChunk.Commit((TUint8*)aAt - (*r)->iChunk.Base(), (TInt)aSize) : KErrNotFound;
	gLock.Signal();
	return e;
	}

extern "C" int phq_pages_decommit(void* aAt, __SIZE_TYPE__ aSize)
	{
	Lock();
	TRange** r = Find(aAt);
	const TInt e = r ? (*r)->iChunk.Decommit((TUint8*)aAt - (*r)->iChunk.Base(), (TInt)aSize) : KErrNotFound;
	gLock.Signal();
	return e;
	}

extern "C" int phq_pages_release(void* aBase)
	{
	Lock();
	TRange** p = Find(aBase);
	TRange* r = p ? *p : 0;
	if (r)
		*p = r->iNext;
	gLock.Signal();
	if (!r)
		return KErrNotFound;
	r->iChunk.Close();
	delete r;
	return KErrNone;
	}

extern "C" int phq_stack(void** aLowest, void** aEnd)
	{
	TThreadStackInfo i;
	const TInt e = RThread().StackInfo(i);
	*aLowest = (void*)i.iLimit;							// (iBase is the end with the higher address)
	*aEnd = (void*)i.iBase;
	return e;
	}
