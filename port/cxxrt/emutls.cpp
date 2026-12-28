// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// emutls.cpp -- thread_local for the 64-bit system: the run-time half of GCC's emulated TLS (__emutls_get_address), and the destructors of
// thread_local and static objects (__cxa_thread_atexit, __cxa_atexit, __cxa_finalize). One copy per process, in phestdcxx.dll: a thread_local variable that several images use has
// one control object, and its index has to mean the same thing to all of them.
//
// Written for this port (GCC's own libgcc/emutls.c keeps its table behind a pthread key; here a look-up is Dll::Tls, one step instead of
// the C library's list search). Both halves live together, because of the order at the end of a thread: the objects are destroyed first,
// in reverse order of construction, and their memory goes last, after the other pthread keys had their turn.
#include <e32std.h>

typedef __SIZE_TYPE__ size_t_;
typedef __UINTPTR_TYPE__ uintptr_t_;

extern "C" {
void* malloc(size_t_);
void* calloc(size_t_, size_t_);
void free(void*);
int pthread_key_create(unsigned*, void (*)(void*));
int pthread_key_delete(unsigned);
int pthread_setspecific(unsigned, const void*);

// the layout GCC emits (tree-emutls.cc, "__emutls_v.NAME")
struct phq_emutls_object
	{
	size_t_ iSize;
	size_t_ iAlign;
	uintptr_t_ iIndex;				// 0 = not used yet; else index + 1
	const void* iInitial;				// the initial value, or 0 = zeros
	};
}

namespace {

struct TExitCall
	{
	void (*iFn)(void*);
	void* iObj;
	void* iDso;					// the image that registered it
	TExitCall* iNext;
	};

struct TThread
	{
	uintptr_t_ iCount;				// slots
	void** iSlots;					// the block of each variable; the allocated address is the word before it
	TExitCall* iExit;
	TInt iRounds;
	TThread* iNext;					// all threads, for __cxa_finalize
	};

uintptr_t_ gCount;
unsigned gKey;
volatile int gKeyState;					// 0 none, 1 being made, 2 ready
int gLock;						// for the lists below; held for a few instructions, never while a destructor runs
TThread* gThreads;
TExitCall* gStatics;					// static objects, newest first

void Lock()
	{
	while (__atomic_exchange_n(&gLock, 1, __ATOMIC_ACQUIRE))
		User::AfterHighRes(100);
	}
void Unlock() { __atomic_store_n(&gLock, 0, __ATOMIC_RELEASE); }

void Fail(TInt aReason)
	{
	User::Panic(_L("phestdcxx-tls"), aReason);
	}

// takes the newest entry of an image (0 = of any) out of a list
TExitCall* Take(TExitCall** aList, const void* aDso)
	{
	Lock();
	while (*aList && aDso && (*aList)->iDso != aDso)
		aList = &(*aList)->iNext;
	TExitCall* e = *aList;
	if (e)
		*aList = e->iNext;
	Unlock();
	return e;
	}

void RunExitCalls(TExitCall** aList, const void* aDso)
	{
	while (TExitCall* e = Take(aList, aDso))	// one at a time: a destructor may register more
		{
		e->iFn(e->iObj);
		free(e);
		}
	}

int AddExitCall(TExitCall** aList, void (*aFn)(void*), void* aObj, void* aDso)
	{
	TExitCall* e = (TExitCall*)malloc(sizeof(TExitCall));
	if (!e)
		return -1;
	e->iFn = aFn;
	e->iObj = aObj;
	e->iDso = aDso;
	Lock();
	e->iNext = *aList;
	*aList = e;
	Unlock();
	return 0;
	}

void ThreadEnd(void* aThread)
	{
	TThread* t = (TThread*)aThread;
	RunExitCalls(&t->iExit, 0);
	// the destructors of other keys may still read thread_local variables: stay for the next rounds (POSIX: 4)
	if (++t->iRounds < 3 && pthread_setspecific(gKey, t) == 0)
		return;
	Lock();
	for (TThread** p = &gThreads; *p; p = &(*p)->iNext)
		if (*p == t)
			{
			*p = t->iNext;
			break;
			}
	Unlock();
	for (uintptr_t_ i = 0; i < t->iCount; ++i)
		if (t->iSlots[i])
			free(((void**)t->iSlots[i])[-1]);
	free(t->iSlots);
	Dll::SetTls(0);
	free(t);
	}

TThread* NewThread()
	{
	if (__atomic_load_n(&gKeyState, __ATOMIC_ACQUIRE) != 2)
		{
		int none = 0;
		if (__atomic_compare_exchange_n(&gKeyState, &none, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
			{
			if (pthread_key_create(&gKey, ThreadEnd) != 0)
				Fail(1);
			__atomic_store_n(&gKeyState, 2, __ATOMIC_RELEASE);
			}
		else
			while (__atomic_load_n(&gKeyState, __ATOMIC_ACQUIRE) != 2)
				User::AfterHighRes(100);
		}
	TThread* t = (TThread*)calloc(1, sizeof(TThread));
	if (!t || Dll::SetTls(t) != KErrNone || pthread_setspecific(gKey, t) != 0)
		Fail(2);
	Lock();
	t->iNext = gThreads;
	gThreads = t;
	Unlock();
	return t;
	}

inline TThread* Thread()
	{
	TThread* t = (TThread*)Dll::Tls();
	return t ? t : NewThread();
	}

void* NewBlock(TThread* t, phq_emutls_object* o, uintptr_t_ i)
	{
	if (i >= t->iCount)
		{
		uintptr_t_ n = i + 32;
		void** s = (void**)calloc(n, sizeof(void*));
		if (!s)
			Fail(3);
		for (uintptr_t_ k = 0; k < t->iCount; ++k)
			s[k] = t->iSlots[k];
		free(t->iSlots);
		t->iSlots = s;
		t->iCount = n;
		}
	size_t_ align = o->iAlign < sizeof(void*) ? sizeof(void*) : o->iAlign;
	char* raw = (char*)malloc(o->iSize + align + sizeof(void*));
	if (!raw)
		Fail(4);
	char* p = (char*)(((uintptr_t_)raw + sizeof(void*) + align - 1) & ~(uintptr_t_)(align - 1));
	((void**)p)[-1] = raw;
	if (o->iInitial)
		Mem::Copy(p, o->iInitial, (TInt)o->iSize);
	else
		Mem::FillZ(p, (TInt)o->iSize);
	t->iSlots[i] = p;
	return p;
	}

} // namespace

extern "C" {

EXPORT_C void* __emutls_get_address(phq_emutls_object* o)
	{
	uintptr_t_ i = __atomic_load_n(&o->iIndex, __ATOMIC_ACQUIRE);
	if (!i)
		{
		uintptr_t_ n = __atomic_add_fetch(&gCount, 1, __ATOMIC_ACQ_REL);	// (an index lost in a race is never used)
		if (__atomic_compare_exchange_n(&o->iIndex, &i, n, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
			i = n;
		}
	--i;
	TThread* t = Thread();
	if (i < t->iCount && t->iSlots[i])
		return t->iSlots[i];
	return NewBlock(t, o, i);
	}

// a common (tentative) __thread variable of C, defined in several files: the largest one counts
EXPORT_C void __emutls_register_common(phq_emutls_object* o, size_t_ aSize, size_t_ aAlign, const void* aInitial)
	{
	if (o->iSize < aSize)
		{
		o->iSize = aSize;
		o->iInitial = 0;
		}
	if (o->iAlign < aAlign)
		o->iAlign = aAlign;
	if (aInitial && aSize == o->iSize)
		o->iInitial = aInitial;
	}

EXPORT_C int __cxa_atexit(void (*aFn)(void*), void* aObj, void* aDso)
	{
	return AddExitCall(&gStatics, aFn, aObj, aDso);
	}

EXPORT_C int __cxa_thread_atexit(void (*aFn)(void*), void* aObj, void* aDso)
	{
	return AddExitCall(&Thread()->iExit, aFn, aObj, aDso);
	}

// The end of an image (aDso, called by its entry point: port/toolchain/dll_end.cpp) or of the program (0, called by exit():
// port/toolchain/exe_end.cxx): first the thread_local objects of this thread, then the static ones ([basic.start.term]). Of an image that
// goes while the program runs, the thread_local objects of other threads are not destroyed: that would have to happen in those threads.
EXPORT_C void __cxa_finalize(void* aDso)
	{
	if (TThread* t = (TThread*)Dll::Tls())
		RunExitCalls(&t->iExit, aDso);
	RunExitCalls(&gStatics, aDso);
	if (!aDso)
		return;
	TExitCall* gone = 0;
	Lock();
	for (TThread* t = gThreads; t; t = t->iNext)
		for (TExitCall** p = &t->iExit; *p; )
			if ((*p)->iDso == aDso)
				{
				TExitCall* e = *p;
				*p = e->iNext;
				e->iNext = gone;
				gone = e;
				}
			else
				p = &(*p)->iNext;
	Unlock();
	while (TExitCall* e = gone)
		{
		gone = e->iNext;
		free(e);
		}
	}

// phestdcxx.dll itself goes, after every image that needs it
__attribute__((visibility("hidden"))) void phq_runtime_end()
	{
	if (gKeyState != 2)
		return;
	pthread_key_delete(gKey);			// or the C library calls ThreadEnd when a thread ends later
	Dll::FreeTls();
	}

} // extern "C"
