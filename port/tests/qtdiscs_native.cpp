// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// qtdiscs_native.cpp -- looks at the screen through the window server, from a thread of its own with its own session: the server copies between
// two of its own actions, so the copy is what it has composed, never something half done
#include <e32base.h>
#include <e32debug.h>
#include <w32std.h>
#include <fbs.h>

struct TBox
	{
	TInt x0, y0, x1, y1, n;
	void Clear() { x0 = y0 = KMaxTInt; x1 = y1 = -1; n = 0; }
	void Add(TInt x, TInt y) { x0 = Min(x0, x); y0 = Min(y0, y); x1 = Max(x1, x); y1 = Max(y1, y); ++n; }
	TInt W() const { return n ? x1 - x0 + 1 : 0; }
	TInt H() const { return n ? y1 - y0 + 1 : 0; }
	};

static TBool Near(TUint32 aPixel, TUint32 aColour)
	{
	TInt d = 0;
	for (TInt s = 0; s < 24; s += 8)
		d += Abs(TInt(aPixel >> s & 0xff) - TInt(aColour >> s & 0xff));
	return d < 40;
	}

static void WatchL(TInt aCount, TInt aWaitUs, TInt aWidth, TInt& aDamaged, TInt& aMoved)
	{
	RWsSession ws;
	User::LeaveIfError(ws.Connect());
	CleanupClosePushL(ws);
	CWsScreenDevice* screen = new(ELeave) CWsScreenDevice(ws);
	CleanupStack::PushL(screen);
	User::LeaveIfError(screen->Construct());
	CFbsBitmap* copy = new(ELeave) CFbsBitmap;
	CleanupStack::PushL(copy);
	const TSize size(aWidth, screen->SizeInPixels().iHeight);
	User::LeaveIfError(copy->Create(size, EColor16MU));
	TInt lastX = -1, lastY = -1;
	for (TInt i = 0; i < aCount; ++i)
		{
		User::After(aWaitUs);
		User::LeaveIfError(screen->CopyScreenToBitmap(copy, TRect(size)));
		TBox blue, red;
		blue.Clear();
		red.Clear();
		copy->BeginDataAccess();
		const TInt stride = copy->DataStride() / 4;
		const TUint32* line = copy->DataAddress();
		for (TInt y = 0; y < size.iHeight; ++y, line += stride)
			for (TInt x = 0; x < size.iWidth; ++x)
				if (Near(line[x], 0x3a86d8))
					blue.Add(x, y);
				else if (Near(line[x], 0xe4572e))
					red.Add(x, y);
		copy->EndDataAccess(ETrue);
		// (the edges are antialiased: a disc between two pixels can be one smaller)
		if (blue.W() < 29 || blue.H() < 29 || blue.W() > 31 || blue.H() > 31 || red.W() < 17 || red.H() < 17 || red.W() > 19 || red.H() > 19)
			if (++aDamaged <= 12)
				RDebug::Printf("[qtdiscs] copy %d: blue %dx%d at %d,%d red %dx%d at %d,%d", i, blue.W(), blue.H(), blue.x0, blue.y0, red.W(), red.H(), red.x0, red.y0);
		if (blue.x0 != lastX || blue.y0 != lastY)
			++aMoved;
		lastX = blue.x0;
		lastY = blue.y0;
		}
	CleanupStack::PopAndDestroy(3);
	}

// 0 or an error; how many of the copies had a disc of a wrong size, and how many showed it elsewhere than the one before
extern "C" int native_watch(int aCount, int aWaitUs, int aWidth, int* aDamaged, int* aMoved)
	{
	CTrapCleanup* const cleanup = CTrapCleanup::New();
	TInt r = RFbsSession::Connect();
	if (r == KErrNone)
		{
		TRAP(r, WatchL(aCount, aWaitUs, aWidth, *aDamaged, *aMoved));
		RFbsSession::Disconnect();
		}
	delete cleanup;
	return r;
	}
