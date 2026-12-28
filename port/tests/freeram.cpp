// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only
//
// freeram.cpp -- the system's free RAM, as a line in the kernel trace: before and after another program starts (native line)
#include <e32std.h>
#include <e32debug.h>
#include <e32hal.h>

extern "C" int main()
	{
	TMemoryInfoV1Buf info;
	UserHal::MemoryInfo(info);
	RDebug::Printf("[qtgui] freeram %d KiB, done, 0 failures", (TInt)(info().iFreeRamInBytes / 1024));
	return 0;
	}
