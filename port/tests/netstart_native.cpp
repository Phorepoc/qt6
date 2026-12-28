// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// netstart_native.cpp -- the time of each step of a first connection, asked from the system itself (see netstart.cpp)
#include <e32base.h>
#include <e32debug.h>
#include <hal.h>
#include <es_sock.h>
#include <in_sock.h>
#include <nifvar.h>

static TInt Freq;
static TUint32 Now() { return User::FastCounter(); }
static TInt Ms(TUint32 aFrom) { return TInt(TInt64(TUint32(Now() - aFrom)) * 1000 / Freq); }

// aRemote: the TCP connection goes there. Every line has the time since the step began
extern "C" void native_steps(const char* aWhat, unsigned aRemote, int aPort)
	{
	HAL::Get(HAL::EFastCounterFrequency, Freq);
	TUint32 t = Now();
	RSocketServ ss;
	TInt r = ss.Connect(8);
	RDebug::Printf("[netstart] %s: session with the socket server %d, %d ms", aWhat, r, Ms(t));
	t = Now();
	RConnection c;
	r = c.Open(ss, KAfInet);
	TUint up = 0;
	c.EnumerateConnections(up);
	RDebug::Printf("[netstart] %s: connection object %d, %d ms; %d connections are up", aWhat, r, Ms(t), up);
	t = Now();
	TRequestStatus started, stage;
	TNifProgressBuf progress;
	c.ProgressNotification(progress, stage);
	c.Start(started);
	while (started == KRequestPending)
		{
		User::WaitForRequest(started, stage);
		if (stage != KRequestPending)
			{
			RDebug::Printf("[netstart] %s:   stage %d error %d after %d ms", aWhat, progress().iStage, progress().iError, Ms(t));
			c.ProgressNotification(progress, stage);
			}
		}
	RDebug::Printf("[netstart] %s: start of the connection %d, %d ms", aWhat, started.Int(), Ms(t));
	c.CancelProgressNotification();
	User::WaitForRequest(stage);
	for (TInt i = 0; i < 2; ++i)
		{
		t = Now();
		RSocket s;
		r = s.Open(ss, KAfInet, KSockStream, KProtocolInetTcp, c);
		RDebug::Printf("[netstart] %s: socket %d, %d ms", aWhat, r, Ms(t));
		TInetAddr to(aRemote, aPort);
		TRequestStatus done;
		t = Now();
		s.Connect(to, done);
		User::WaitForRequest(done);
		RDebug::Printf("[netstart] %s: TCP connect %d: %d, %d ms", aWhat, i + 1, done.Int(), Ms(t));
		s.Close();
		}
	t = Now();
	RHostResolver h;
	r = h.Open(ss, KAfInet, KProtocolInetUdp, c);
	TNameEntry e;
	if (r == KErrNone)
		r = h.GetByName(_L("example.com"), e);
	RDebug::Printf("[netstart] %s: name of a server %d, %d ms", aWhat, r, Ms(t));
	h.Close();
	c.Close();
	ss.Close();
	}

extern "C" void native_connections(const char* aWhat)
	{
	RSocketServ ss;
	RConnection c;
	TUint up = 0;
	if (ss.Connect(4) == KErrNone && c.Open(ss, KAfInet) == KErrNone)
		c.EnumerateConnections(up);
	RDebug::Printf("[netstart] %s: %d connections are up", aWhat, up);
	c.Close();
	ss.Close();
	}

extern "C" int native_ms(void)
	{
	static TUint32 first;
	HAL::Get(HAL::EFastCounterFrequency, Freq);
	if (!first)
		first = Now();
	return Ms(first);
	}
