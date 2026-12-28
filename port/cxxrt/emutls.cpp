// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// emutls.cpp -- thread_local for the 64-bit system: the run-time half of GCC's emulated TLS (__emutls_get_address) and the destructors of
// thread_local objects (__cxa_thread_atexit). One copy per process, in phestdcxx.dll: a thread_local variable that several images use has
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
	TExitCall* iNext;
	};

struct TThread
	{
	uintptr_t_ iCount;				// slots
	void** iSlots;					// the block of each variable; the allocated address is the word before it
	TExitCall* iExit;
	TInt iRounds;
	};

uintptr_t_ gCount;
unsigned gKey;
volatile int gKeyState;					// 0 none, 1 being made, 2 ready

void Fail(TInt aReason)
	{
	User::Panic(_L("phestdcxx-tls"), aReason);
	}

void RunExitCalls(TThread* t)
	{
	while (TExitCall* e = t->iExit)
		{
		t->iExit = e->iNext;			// a destructor may register more
		e->iFn(e->iObj);
		free(e);
		}
	}

void ThreadEnd(void* aThread)
	{
	TThread* t = (TThread*)aThread;
	RunExitCalls(t);
	// the destructors of other keys may still read thread_local variables: stay for the next rounds (POSIX: 4)
	if (++t->iRounds < 3 && pthread_setspecific(gKey, t) == 0)
		return;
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

// The thread that runs exit() (main's) has its objects destroyed by phq_thread_atexit_main, which __cxa_thread_atexit registers once with
// atexit(): [basic.start.term] wants them gone before the first static object.
int atexit(void (*)(void));
static TThreadId MainId() { return RThread().Id(); }
static TUint64 gMain;
// Static objects (__cxa_atexit): newest first, those registered by a destructor included.
static TExitCall* gStatics;
static void phq_thread_atexit_main()
	{
	if (MainId().Id() == gMain)
		if (TThread* t = (TThread*)Dll::Tls())
			RunExitCalls(t);
	while (TExitCall* e = __atomic_load_n(&gStatics, __ATOMIC_ACQUIRE))
		{
		if (!__atomic_compare_exchange_n(&gStatics, &e, e->iNext, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
			continue;
		e->iFn(e->iObj);			// (the entry is not freed: the process ends)
		}
	}
// aDso is not kept: the objects of an image that is unloaded before the end of the process are destroyed at the end, not at the unload.
// Images with C++ static objects must therefore stay loaded (Qt: QLibrary::PreventUnloadHint).
EXPORT_C int __cxa_atexit(void (*aFn)(void*), void* aObj, void* /*aDso*/)
	{
	TExitCall* e = (TExitCall*)malloc(sizeof(TExitCall));
	if (!e)
		return -1;
	e->iFn = aFn;
	e->iObj = aObj;
	e->iNext = __atomic_load_n(&gStatics, __ATOMIC_ACQUIRE);
	while (!__atomic_compare_exchange_n(&gStatics, &e->iNext, e, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
		;
	return 0;
	}
EXPORT_C int __cxa_thread_atexit(void (*aFn)(void*), void* aObj, void* /*aDso*/)
	{
	TThread* t = Thread();
	TExitCall* e = (TExitCall*)malloc(sizeof(TExitCall));
	if (!e)
		return -1;
	e->iFn = aFn;
	e->iObj = aObj;
	e->iNext = t->iExit;
	t->iExit = e;
	return 0;
	}
// called by the start of phestdcxx.dll, on the main thread
__attribute__((constructor)) static void phq_tls_start()
	{
	gMain = MainId().Id();
	atexit(phq_thread_atexit_main);
	}

} // extern "C"
