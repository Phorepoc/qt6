// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_trust.cpp -- the user's changes to the certificate authorities of the system (Control Panel, Certificates), from the certificate
// store's server. The property says whether there are any: 0 = no server has run yet, odd = there are.
#include <e32std.h>
#include <e32property.h>
#include <stdlib.h>

namespace
	{
	const TUid KStore = {0x101F72A6};						// the server's third UID and the property's category
	const TUint KSerial = 1;
	const TInt KGetChanges = 200;

	class RStore : public RSessionBase
		{
	public:
		TInt Connect()
			{
			const TVersion v(1, 2, 0);						// the store of files, the protocol
			TInt r = CreateSession(_L("!FSTokenServer"), v, 1);
			if (r != KErrNotFound && r != KErrServerTerminated)
				return r;
			RProcess p;
			r = p.Create(_L("fstokenserver"), KNullDesC, TUidType(KNullUid, KNullUid, KStore));
			if (r == KErrNone)
				{
				TRequestStatus s;
				p.Rendezvous(s);
				if (s == KRequestPending)
					p.Resume();
				else
					p.Kill(0);
				User::WaitForRequest(s);
				r = p.ExitType() == EExitPanic ? KErrGeneral : s.Int();
				p.Close();
				}
			if (r != KErrNone && r != KErrAlreadyExists)
				return r;
			return CreateSession(_L("!FSTokenServer"), v, 1);
			}
		TInt Changes(TDes8& aTo) { return SendReceive(KGetChanges, TIpcArgs(0, 0, 0, &aTo)); }
		};

	TInt Serial()
		{
		TInt n = 0;
		return RProperty::Get(KStore, KSerial, n) == KErrNone ? n : 0;
		}
	}

// 0: *aData is what the server said (free() it), or 0 when there are no changes or there is no store (then the system's own authorities
// count). Another value is an error: what the user wants is unknown, and nothing may be trusted.
extern "C" int phq_trust_changes(unsigned char** aData, int* aLength)
	{
	*aData = 0;
	*aLength = 0;
	RStore s;
	TInt n = Serial();
	if (n != 0 && !(n & 1))
		return KErrNone;
	TInt r = s.Connect();									// (its first start defines the property)
	if (n == 0)
		{
		n = Serial();
		if (n == 0 || !(n & 1))
			{
			if (r == KErrNone)
				s.Close();
			return KErrNone;
			}
		}
	if (r != KErrNone)
		return r;
	for (TInt size = 4096, tries = 0; tries < 4; ++tries)
		{
		TUint8* b = (TUint8*)malloc(size);
		if (!b)
			{
			r = KErrNoMemory;
			break;
			}
		TPtr8 p(b, size, size);
		r = s.Changes(p);
		if (r == KErrNone)
			{
			*aData = b;
			*aLength = p.Length();
			break;
			}
		const TInt needed = r == KErrOverflow && p.Length() >= 4 ? b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24 : 0;
		free(b);
		if (needed <= size || needed > 0x400000)
			break;
		size = needed;
		}
	s.Close();
	return r;
	}
