// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtguitest_native.cpp -- what the test asks the system itself: free memory, the window server, a note that waits (native line)
#include <e32base.h>
#include <hal.h>
#include <e32hal.h>
#include <coemain.h>
#include <aknnotewrappers.h>

extern "C" long long native_free_ram(void)
	{
	TMemoryInfoV1Buf info;
	UserHal::MemoryInfo(info);
	return info().iFreeRamInBytes;
	}

extern "C" unsigned native_us(void)					// finer than the C library's clock (a millisecond)
	{
	static TInt freq;
	static TUint32 last;
	static TUint64 count;
	if (!freq)
		HAL::Get(HAL::EFastCounterFrequency, freq);
	const TUint32 now = User::FastCounter();
	count += (TUint32)(now - last);
	last = now;
	return (unsigned)(count * 1000000 / freq);
	}

extern "C" int native_heap_used(void)
	{
	TInt size = 0;
	User::Heap().AllocSize(size);
	return size;
	}

extern "C" void native_sync(void)
	{
	CCoeEnv::Static()->WsSession().Finish();
	}

static void NoteL(TInt& aResult)
	{
	CAknInformationNote* n = new (ELeave) CAknInformationNote(ETrue);		// ETrue: ExecuteLD waits until it goes
	n->SetTimeout(CAknNoteDialog::ELongTimeout);
	aResult = n->ExecuteLD(_L("A note of the system"));
	}

extern "C" int native_note(void)
	{
	TInt result = 0;
	TRAPD(r, NoteL(result));
	return r != KErrNone ? r : result;
	}
