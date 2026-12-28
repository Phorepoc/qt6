// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtcontrolstest_native.cpp -- what the test asks the system itself: free memory, heap, and the processor time of every process (native line)
#include <e32std.h>
#include <e32debug.h>
#include <e32hal.h>
#include <phq_native.h>

extern "C" long long native_free_ram(void)
	{
	TMemoryInfoV1Buf info;
	UserHal::MemoryInfo(info);
	return info().iFreeRamInBytes;
	}

extern "C" int native_heap_used(void)
	{
	TInt size = 0;
	User::Heap().AllocSize(size);
	return size;
	}

const TInt KMaxThreads = 512;
struct TSeen { TUint64 iId; TInt64 iUs; TInt64 iDelta; };
static TSeen Seen[KMaxThreads];
static TInt SeenCount;

// Processor time of the threads since the last call. Traces those above half a percent of one processor. A thread that ended in between is
// missing, a new one counts from its start. All threads together, the idle ones included, have to give the interval for each processor; the
// kernel's times gave twice that on the 64-bit PC image, so everything is scaled by the sum. Returns the time of this process in microseconds.
extern "C" long long native_cpu(long long aInterval, int aTrace)
	{
	static TSeen now[KMaxThreads];
	TInt n = 0;
	TInt64 own = 0, all = 0, sum = 0;
	const TProcessId self = RProcess().Id();
	TFindThread find(_L("*"));
	TFullName name;
	while (n < KMaxThreads && find.Next(name) == KErrNone)
		{
		RThread t;
		if (t.Open(find) != KErrNone)
			continue;
		TTimeIntervalMicroSeconds us(0);
		const TInt r = t.GetCpuTime(us);
		const TUint64 id = t.Id().Id();
		RProcess p;
		const TBool mine = t.Process(p) == KErrNone && p.Id() == self;
		p.Close();
		t.Close();
		if (r != KErrNone)
			{
			RDebug::Printf("[qtcontrols] GetCpuTime %d", r);
			return r;
			}
		TInt64 d = us.Int64();
		for (TInt i = 0; i < SeenCount; ++i)
			if (Seen[i].iId == id)
				{
				d -= Seen[i].iUs;
				break;
				}
		now[n].iId = id;
		now[n].iDelta = d;
		sum += d;
		now[n++].iUs = us.Int64();
		const TBool idle = name.Find(_L("::Null")) >= 0;
		if (mine)
			own += d;
		if (!idle)
			all += d;
		}
	const TInt64 should = aInterval * phq_cpu_count();
	if (aTrace && should > 0 && sum > 0)
		{
		RDebug::Printf("[qtcontrols]   the kernel's times add up to %d %% of what %d processors have", (TInt)(sum * 100 / should), phq_cpu_count());
		own = own * should / sum;
		all = all * should / sum;
		find.Find(_L("*"));
		while (find.Next(name) == KErrNone)
			{
			RThread t;
			if (t.Open(find) != KErrNone)
				continue;
			const TUint64 id = t.Id().Id();
			t.Close();
			for (TInt i = 0; i < n; ++i)
				{
				const TInt64 d = now[i].iDelta * should / sum;
				if (now[i].iId != id || d * 200 <= aInterval)
					continue;
				TBuf8<80> text;
				text.Copy(name.Right(79));
				RDebug::Printf("[qtcontrols]   %d.%d %% %s", (TInt)(d * 100 / aInterval), (TInt)(d * 1000 / aInterval % 10), text.PtrZ());
				}
			}
		}
	Mem::Copy(Seen, now, n * sizeof(TSeen));
	SeenCount = n;
	if (aTrace && aInterval > 0)
		RDebug::Printf("[qtcontrols]   all but idle %d.%d %% of one processor, %d threads", (TInt)(all * 100 / aInterval), (TInt)(all * 1000 / aInterval % 10), n);
	return own;
	}
