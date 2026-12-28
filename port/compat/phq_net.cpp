// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// phq_net.cpp -- the network interfaces and the addresses of a name, from the TCP/IP stack
#include <e32std.h>
#include <es_sock.h>
#include <in_sock.h>
#include <in_iface.h>
#include "../include/phq_native.h"

static void Address(phq_net_address& aTo, const TInetAddr& aFrom)
	{
	aTo.family = 0;
	if (aFrom.Family() == KAfInet || (aFrom.Family() == KAfInet6 && aFrom.IsV4Mapped()))
		{
		const TUint32 a = aFrom.Address();
		aTo.family = 4;
		for (TInt i = 0; i < 4; ++i)
			aTo.bytes[i] = (TUint8)(a >> (24 - 8 * i));
		}
	else if (aFrom.Family() == KAfInet6)
		{
		aTo.family = 6;
		Mem::Copy(aTo.bytes, aFrom.Ip6Address().u.iAddr8, 16);
		}
	}

// One entry for each address of each interface: seen(arg, entry). 0 or a negative error of the system.
extern "C" int phq_net_interfaces(void (*aSeen)(void*, const phq_net_interface*), void* aArg)
	{
	RSocketServ ss;
	TInt r = ss.Connect(4);
	if (r != KErrNone)
		return r;
	RSocket s;
	r = s.Open(ss, KAfInet, KSockDatagram, KProtocolInetUdp);
	if (r == KErrNone)
		{
		r = s.SetOpt(KSoInetEnumInterfaces, KSolInetIfCtrl);
		TPckgBuf<TSoInetInterfaceInfo> p;
		while (r == KErrNone && s.GetOpt(KSoInetNextInterface, KSolInetIfCtrl, p) == KErrNone)
			{
			const TSoInetInterfaceInfo& i = p();
			phq_net_interface e;
			Mem::FillZ(&e, sizeof(e));
			TPtr16 name((TUint16*)e.name, sizeof(e.name) / 2);
			name.Copy(i.iName.Left(name.MaxLength()));
			e.name_length = name.Length();
			TPckgBuf<TSoInetIfQuery> q;
			q().iName = i.iName;
			if (s.GetOpt(KSoInetIfQueryByName, KSolInetIfQuery, q) == KErrNone)
				e.index = q().iIndex;
			e.up = i.iState == EIfUp || i.iState == EIfBusy;
			e.mtu = i.iMtu;
			e.loopback = (i.iFeatures & KIfIsLoopback) != 0;
			e.point_to_point = (i.iFeatures & KIfIsPointToPoint) != 0;
			e.can_broadcast = (i.iFeatures & KIfCanBroadcast) != 0;
			e.can_multicast = (i.iFeatures & KIfCanMulticast) != 0;
			Address(e.address, i.iAddress);
			Address(e.mask, i.iNetMask);
			if (e.address.family == 4 && e.mask.family == 6)	// (ffff:ffff:ffff:ffff:ffff:ffff:ffff:ff00)
				{
				e.mask.family = 4;
				Mem::Copy(e.mask.bytes, e.mask.bytes + 12, 4);
				}
			Address(e.broadcast, i.iBrdAddr);
			if (i.iHwAddr.Family() != KAFUnspec)
				{
				const TPtrC8 hw(TLinkAddr::Cast(i.iHwAddr).Address());
				e.hardware_length = Min(hw.Length(), (TInt)sizeof(e.hardware));
				Mem::Copy(e.hardware, hw.Ptr(), e.hardware_length);
				}
			aSeen(aArg, &e);
			}
		s.Close();
		}
	ss.Close();
	return r;
	}

// (The C library's getaddrinfo() cuts IPv6 addresses)
extern "C" int phq_net_lookup(const char* aName, void (*aSeen)(void*, const phq_net_address*), void* aArg)
	{
	TBuf<256> name;
	const TPtrC8 n((const TUint8*)aName);
	if (n.Length() > name.MaxLength())
		return 1;
	name.Copy(n);
	RSocketServ ss;
	TInt r = ss.Connect(4);
	if (r != KErrNone)
		return r;
	RHostResolver h;
	r = h.Open(ss, KAfInet, KProtocolInetUdp);
	if (r == KErrNone)
		{
		TNameEntry e;
		TInt seen = 0;
		for (r = h.GetByName(name, e); r == KErrNone; r = h.Next(e))
			{
			phq_net_address a;
			Address(a, TInetAddr(e().iAddr));
			if (a.family)
				{
				aSeen(aArg, &a);
				++seen;
				}
			}
		if (seen)
			r = KErrNone;
		else if (r == KErrNotFound || r == KErrEof || r == -5120 || r == -5131)	// (KErrDndNameNotFound, KErrDndNoRecord: the resolver's)
			r = 1;
		h.Close();
		}
	ss.Close();
	return r;
	}
