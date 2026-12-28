// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtaotest_native.cpp -- native Symbian code in the thread of a Qt event loop: an active object with a timer. (Compiled on the native line.)
#include <e32base.h>

class CTicker : public CActive
	{
public:
	CTicker(void (*aFn)(void*, int), void* aArg) : CActive(EPriorityStandard), iFn(aFn), iArg(aArg) { CActiveScheduler::Add(this); }
	~CTicker() { Cancel(); iTimer.Close(); }
	TInt Start() { TInt r = iTimer.CreateLocal(); if (r == KErrNone) Next(); return r; }
private:
	void Next() { iTimer.After(iStatus, 50000); SetActive(); }
	void RunL() { ++iCount; if (iCount < 5) Next(); iFn(iArg, iCount); }
	void DoCancel() { iTimer.Cancel(); }
	RTimer iTimer;
	void (*iFn)(void*, int);
	void* iArg;
	TInt iCount;
	};

extern "C" void* native_ticker_start(void (*aFn)(void*, int), void* aArg)
	{
	CTicker* t = new CTicker(aFn, aArg);
	if (t && t->Start() != KErrNone)
		{
		delete t;
		t = 0;
		}
	return t;
	}
extern "C" void native_ticker_stop(void* t) { delete (CTicker*)t; }

// a modal native wait inside a slot: the scheduler is started again (as a dialog's ExecuteLD does)
class CStopper : public CActive
	{
public:
	CStopper() : CActive(EPriorityStandard) { CActiveScheduler::Add(this); iTimer.CreateLocal(); }
	~CStopper() { Cancel(); iTimer.Close(); }
	void Wait(TInt aMs) { iTimer.After(iStatus, aMs * 1000); SetActive(); iWait.Start(); }
private:
	void RunL() { iWait.AsyncStop(); }
	void DoCancel() { iTimer.Cancel(); }
	RTimer iTimer;
	CActiveSchedulerWait iWait;
	};
extern "C" void native_modal_wait(int aMs)
	{
	CStopper* s = new CStopper;
	if (s)
		s->Wait(aMs);
	delete s;
	}
