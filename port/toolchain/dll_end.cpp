// Copyright The Phorepoc Authors
// SPDX-License-Identifier: LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
//
// dll_end.cpp -- in front of the system's DLL entry point: when the image is unloaded, its static objects are destroyed. The system's own
// entry point runs the constructors only (its libraries have no such objects). p64ld.py compiles that one with another name for its body
// (x64: _E32Dll_Body, arm64: _E32Dll) and links this file.
#include <e32std.h>
#include <u32std.h>

#ifdef __aarch64__
#define BODY _E32Dll
#else
#define BODY _E32Dll_Body
#endif

extern "C" {
__attribute__((visibility("hidden"))) TInt phq_system_dll_entry(TInt aReason);
void __cxa_finalize(void* aDso);
__attribute__((weak, visibility("hidden"))) void phq_runtime_end();		// phestdcxx.dll has one
extern void* __dso_handle __attribute__((visibility("hidden")));

__attribute__((visibility("hidden"))) TInt BODY(TInt aReason)
	{
	if (aReason == KModuleEntryReasonProcessDetach)
		{
		__cxa_finalize(&__dso_handle);
		if (phq_runtime_end)
			phq_runtime_end();
		}
	return phq_system_dll_entry(aReason);
	}
}
