#!/usr/bin/env python3
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only WITH LicenseRef-Phorepoc-Build-Output-Exception-1.0
"""rt.py --arch A OUT -- what every image of the port links, from the system's own build rules (the pdk's build_mmp_x32.py): the entry
points of programs and DLLs, Dll::Tls, main()'s start code; and the two compile lines the port uses (the flags of a native Symbian source
in OUT/rt.flags; the wrapper OUT/../bin/sym-g++)."""
import os
import subprocess
import sys

out = sys.argv.pop()
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.environ["PHOREPOC_PDK"], "tools", "emitter"))
import build_mmp_x32 as B  # noqa: E402
import mmp as MMP  # noqa: E402

os.makedirs(out, exist_ok=True)
sys.path.insert(0, os.path.join(os.environ["PHOREPOC_PDK"], "tools"))
import openc_cflags as O  # noqa: E402
tdir = "/tmp/openc-template"
os.makedirs(tdir, exist_ok=True)
tpl = os.path.join(tdir, "openc_client.mmp")
open(tpl, "w", newline="\n").write(O.TEMPLATE)
m = MMP.parse(tpl, B.MMP_DEFS)


def flags(kind):
    return B.lp64_flags_view(B.BASE_FLAGS + B.BASE_DEFS + [kind, "-D__SOFTFP="] + B.BASE_INCS + ["-I" + p for p in m.sysinc] +
                             ["-include", MMP.variant_for(m.path)] + B.PRE)


def cc(src, obj, kind):
    r = subprocess.run([B.CC.replace("gcc", "g++"), *flags(kind), "-c", src, "-o", os.path.join(out, obj)], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("rt.py: %s\n%s" % (src, r.stderr[-3000:]))


x86 = B.A["cpu"] == "-D__CPU_X86"
eu = os.path.join(B.EKA, "euser", "epoc")
cc(os.path.join(B.XU, "xu_exe.cpp") if x86 else os.path.join(B.RUNTIME, "exe_entry.cpp"), "rt_exe.o", "-D__EXE__")
cc(B.lp64_source(os.path.join(eu, "up_dll_tls.cpp")), "rt_dll_tls.o", "-D__DLL__")
cc(B.lp64_source(os.path.join(eu, "up_dll_file.cpp")), "rt_dll_file.o", "-D__DLL__")
crt = MMP.parse(os.path.join(MMP.BASE, B.mmp_of(B.C.COMPONENTS["libcrt0"])), B.MMP_DEFS)
print("libcrt0:", crt.sources)
cc(B.lp64_source(crt.sources[0]), "rt_crt0.o", "-D__EXE__")
open(os.path.join(out, "rt.flags"), "w", newline="\n").write("\n".join(flags("-D__DLL__")) + "\n")
open(os.path.join(out, "rt.entry"), "w", newline="\n").write((os.path.join(B.XU, "xu_dll.cpp") if x86 else os.path.join(B.RUNTIME, "dll_entry.cpp")) + "\n")
w = os.path.join(os.path.dirname(out.rstrip("/")), "bin", "sym-g++")
os.makedirs(os.path.dirname(w), exist_ok=True)
with open(w, "w", newline="\n") as f:
    f.write("#!/bin/sh\nexec %s %s \"$@\"\n" % (B.CC.replace("gcc", "g++"), " ".join("'%s'" % x for x in flags("-D__DLL__"))))
os.chmod(w, 0o755)
print("rt.py: done", out)
