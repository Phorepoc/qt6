// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_loop.cpp -- waiting of an event loop on the thread's active scheduler, whoever owns it: the control environment (CCoeEnv) of an
// application, other native code, or, in a thread that has none, this file. The thread sleeps in the scheduler's WaitForAnyRequest(); what
// wakes it is a wake-up from any thread, the timer, or a request of any other active object of the thread, whose RunL then runs here.
//
// Native code may start a loop of its own inside (a dialog that waits, CActiveSchedulerWait). Then nobody is in phq_loop_wait(), but the
// wake-up and the timer are active objects like the others and run in that loop: they call the owner back (phq_loop_serve_nested), who
// does what is due. The timer therefore stays armed all the time, not only while phq_loop_wait() waits. C interface: phq_native.h.
#include <e32base.h>
#include <e32debug.h>
#include <hal.h>
#include "../include/phq_native.h"

struct phq_loop
	{
	void Ran(TBool& aFlag);
	void Arm(TInt64 aMicroSeconds);
	CActiveScheduler* iOwn;							// 0 = the thread had one
	CTrapCleanup* iCleanup;
	class CLoopWake* iWake;
	class CLoopTimer* iTimer;
	class CLoopEnd* iEnd;
	RThread iThread;
	TInt iStray;
	TInt iWaitDepth;								// the scheduler's depth in phq_loop_wait(); -1 = not in it
	void (*iServe)(void*);
	void* iServeArg;
	TBool iServing;
	TUint64 iDue;									// fast counter value of the armed timer
	TUint64 iFreq;
	};

class CLoopWake : public CActive
	{
public:
	CLoopWake(phq_loop& aLoop) : CActive(EPriorityStandard), iLoop(aLoop) { CActiveScheduler::Add(this); Arm(); }
	~CLoopWake() { Cancel(); }
	void Wake(RThread& aThread)						// from any thread
		{
		if (__atomic_exchange_n(&iPosted, 1, __ATOMIC_ACQ_REL) == 0)
			{
			TRequestStatus* s = &iStatus;
			aThread.RequestComplete(s, KErrNone);
			}
		}
	TBool iRan;
private:
	void Arm()
		{
		iStatus = KRequestPending;
		SetActive();
		__atomic_store_n(&iPosted, 0, __ATOMIC_RELEASE);
		}
	void RunL() { Arm(); iLoop.Ran(iRan); }
	void DoCancel()
		{
		if (__atomic_exchange_n(&iPosted, 1, __ATOMIC_ACQ_REL) == 0)
			{
			TRequestStatus* s = &iStatus;
			User::RequestComplete(s, KErrCancel);
			}
		}
	phq_loop& iLoop;
	TInt iPosted;
	};

class CLoopTimer : public CActive
	{
public:
	CLoopTimer(phq_loop& aLoop) : CActive(EPriorityStandard), iLoop(aLoop) { CActiveScheduler::Add(this); }
	~CLoopTimer() { Cancel(); iTimer.Close(); }
	TInt Create() { return iTimer.CreateLocal(); }
	void After(TInt aMicroSeconds) { Cancel(); iTimer.HighRes(iStatus, aMicroSeconds); SetActive(); }
	TBool iRan;
private:
	void RunL() { iLoop.Ran(iRan); }
	void DoCancel() { iTimer.Cancel(); }
	phq_loop& iLoop;
	RTimer iTimer;
	};

// below every other object: has run = everything that was ready has run
class CLoopEnd : public CActive
	{
public:
	CLoopEnd(phq_loop& aLoop) : CActive(KMinTInt / 2), iLoop(aLoop) { CActiveScheduler::Add(this); }
	~CLoopEnd() { Cancel(); }
	void Post() { if (!IsActive()) { iStatus = KRequestPending; SetActive(); TRequestStatus* s = &iStatus; User::RequestComplete(s, KErrNone); } }
	TBool iRan;
private:
	void RunL() { iLoop.Ran(iRan); }
	void DoCancel() {}
	phq_loop& iLoop;
	};

// one of the three has run: in phq_loop_wait() a flag is enough, in a loop of native code the owner does its work here
void phq_loop::Ran(TBool& aFlag)
	{
	if (iWaitDepth >= 0 && CActiveScheduler::Current()->StackDepth() == iWaitDepth)
		{
		aFlag = ETrue;
		return;
		}
	if (iServe && !iServing)
		{
		iServing = ETrue;
		(*iServe)(iServeArg);
		iServing = EFalse;
		}
	}

// the timer at now + aMicroSeconds; -1 = none. 0 = as soon as nothing else is ready
void phq_loop::Arm(TInt64 aMicroSeconds)
	{
	if (aMicroSeconds < 0)
		{
		iTimer->Cancel();
		return;
		}
	if (aMicroSeconds == 0)
		{
		iEnd->Post();
		return;
		}
	if (aMicroSeconds > 1800000000)						// (whoever is called then comes back for the rest)
		aMicroSeconds = 1800000000;
	const TUint64 due = User::FastCounter() + aMicroSeconds * iFreq / 1000000;
	const TInt64 off = (TInt64)(due - iDue);
	if (iTimer->IsActive() && off > -(TInt64)(iFreq / 10000) && off < (TInt64)(iFreq / 10000))
		return;											// it is armed for this moment (within 0.1 ms)
	iDue = due;
	iTimer->After((TInt)aMicroSeconds);
	}

extern "C" {

phq_loop* phq_loop_new(void)
	{
	phq_loop* l = (phq_loop*)User::AllocZ(sizeof(phq_loop));
	if (!l)
		return 0;
	l->iWaitDepth = -1;
	TInt freq = 0;
	HAL::Get(HAL::EFastCounterFrequency, freq);
	l->iFreq = freq > 0 ? (TUint)freq : 1000000;
	if (l->iThread.Open(RThread().Id()) != KErrNone)
		{
		User::Free(l);
		return 0;
		}
	if (!User::TrapHandler())
		l->iCleanup = CTrapCleanup::New();
	if (!CActiveScheduler::Current())
		{
		l->iOwn = new CActiveScheduler;
		if (l->iOwn)
			CActiveScheduler::Install(l->iOwn);
		}
	if (CActiveScheduler::Current())
		{
		l->iWake = new CLoopWake(*l);
		l->iTimer = new CLoopTimer(*l);
		l->iEnd = new CLoopEnd(*l);
		}
	if (!l->iWake || !l->iTimer || !l->iEnd || l->iTimer->Create() != KErrNone)
		{
		phq_loop_delete(l);
		return 0;
		}
	return l;
	}

void phq_loop_delete(phq_loop* l)
	{
	if (!l)
		return;
	delete l->iEnd;
	delete l->iTimer;
	delete l->iWake;
	if (l->iOwn)
		{
		CActiveScheduler::Install(0);
		delete l->iOwn;
		}
	delete l->iCleanup;
	l->iThread.Close();
	User::Free(l);
	}

void phq_loop_serve_nested(phq_loop* l, void (*serve)(void*), void* arg)
	{
	l->iServe = serve;
	l->iServeArg = arg;
	}

void phq_loop_wake(phq_loop* l)
	{
	l->iWake->Wake(l->iThread);
	}

void phq_loop_arm(phq_loop* l, long long us)
	{
	l->Arm(us);
	}

int phq_loop_wait(phq_loop* l, long long aTimeOut)
	{
	CActiveScheduler* const s = CActiveScheduler::Current();
	const TInt outer = l->iWaitDepth;					// (an event loop in an event handler)
	l->iWaitDepth = s->StackDepth();
	l->iWake->iRan = EFalse;
	l->iEnd->iRan = EFalse;
	l->iTimer->iRan = EFalse;
	l->Arm(aTimeOut);
	TInt others = 0;
	for (;;)
		{
		TBool wake = l->iWake->iRan, timer = l->iTimer->iRan, end = l->iEnd->iRan;
		s->WaitForAnyRequest();							// virtual: the control environment flushes its window server session here
		TInt err = KErrNone;
		if (!CActiveScheduler::RunIfReady(err, KMinTInt))
			{
			if (l->iStray++ < 5)
				RDebug::Printf("[phq] event loop: a signal without a request (%d)", l->iStray);
			continue;
			}
		if (err != KErrNone)
			s->Error(err);
		if (l->iWake->iRan == wake && l->iTimer->iRan == timer && l->iEnd->iRan == end)
			++others;
		if (l->iEnd->iRan || (aTimeOut != 0 && (l->iWake->iRan || l->iTimer->iRan || others)))
			break;
		}
	l->iWaitDepth = outer;
	return (l->iWake->iRan ? PHQ_LOOP_WOKEN : 0) | (others ? PHQ_LOOP_NATIVE : 0);
	}

} // extern "C"
