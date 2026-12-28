// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// ldrprobe.cpp -- asks the system's loader for images and prints its answers. Arguments, in order:
//   exe:NAME   create a process of the program and end it before it runs       hold:NAME  the same, but keep it until the probe ends
//   lib:NAME   load a DLL into the probe and close it again                    keep:NAME  the same, but keep it loaded
//   segs       the code segments that are loaded and match "Qt6" or "phestdcxx"
#include <e32std.h>
#include <e32debug.h>
#include <e32svr.h>
#include <string.h>

static void Segs()
	{
	TFindLibrary f(_L("*"));
	TFullName n;
	while (f.Next(n) == KErrNone)
		if (n.FindF(_L("qt6")) >= 0 || n.FindF(_L("phestdcxx")) >= 0 || n.FindF(_L("pheeh")) >= 0)
			RDebug::Print(_L("[ldrprobe]   seg %S"), &n);
	}

int main(int argc, char** argv)
	{
	RProcess held[8];
	RLibrary kept[32];
	TInt nh = 0, nk = 0;
	for (int i = 1; i < argc; ++i)
		{
		const char* a = argv[i];
		const char* c = strchr(a, ':');
		if (!strcmp(a, "segs")) { Segs(); continue; }
		if (!c) continue;
		TBuf<128> name;
		name.Copy(TPtrC8((const TUint8*)c + 1));
		TUint32 t = User::NTickCount();
		TInt r = KErrArgument;
		if (*a == 'e' || *a == 'h')
			{
			RProcess p;
			r = p.Create(name, KNullDesC);
			if (r == KErrNone && *a == 'h' && nh < 8)
				held[nh++] = p;
			else if (r == KErrNone)
				{
				p.Kill(0);
				p.Close();
				}
			}
		else
			{
			RLibrary l;
			r = l.Load(name);
			if (r == KErrNone && *a == 'k' && nk < 32)
				kept[nk++] = l;
			else if (r == KErrNone)
				l.Close();
			}
		RDebug::Printf("[ldrprobe] %s: %d, %d ms", a, r, User::NTickCount() - t);
		}
	while (nh)
		{
		held[--nh].Kill(0);
		held[nh].Close();
		}
	while (nk)
		kept[--nk].Close();
	RDebug::Printf("[ldrprobe] done");
	return 0;
	}
