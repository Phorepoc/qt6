// Copyright The Phorepoc Authors
// SPDX-License-Identifier: GPL-3.0-or-later
//
// emutls_plugin.cc -- a GCC plug-in (a build tool, nothing of it ends up in what is compiled): thread_local and __thread through
// __emutls_get_address. An image of 64-bit Phorepoc OS has no TLS segment and the thread register belongs to the kernel. GCC has the
// lowering (its targets without TLS use it) but, other than Clang, no option for it: the target hook "have_tls" is fixed when
// the compiler is configured. This turns it off for one compilation.
#include "gcc-plugin.h"
#include "plugin-version.h"
#include "tm.h"
#include "target.h"

int plugin_is_GPL_compatible;

int plugin_init(struct plugin_name_args*, struct plugin_gcc_version* version)
	{
	if (!plugin_default_version_check(version, &gcc_version))
		return 1;
	targetm.have_tls = false;
	return 0;
	}
