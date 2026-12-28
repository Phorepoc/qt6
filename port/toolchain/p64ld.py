#!/usr/bin/env python3
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only WITH LicenseRef-Phorepoc-Build-Output-Exception-1.0
"""p64ld -- the link step of a CMake (or any other) build for the 64-bit system: objects and archives in, an image out.

    p64ld.py --dll|--exe [--uid3 N] [--caps N] [--heap MIN,MAX] [--stack N] [--defs DIR] -o OUT inputs...

Inputs: .o, .a, X.dll (an image of the port: X.dll.elf and X.dll.lp64.def beside it), -lNAME, @response files. Beside OUT it leaves OUT.elf (what
other images link against), OUT.lp64.def (the export list, ordinal = line) and OUT.map on request (P64LD_MAP=1).

Other than the registry build it links no stub for a missing function: an undefined name is an error and lists itself, which is also
what makes the function checks of a configure step true.

Export ordinals: the frozen list DIR/<name>.def first (never reordered, "-" for a name that went away), then new names sorted. The
grown list is written to OUT.lp64.def; freeze it with scripts/freeze.sh when a version is published.

Environment (set by the toolchain file or env.sh): P64_ARCH, P64_PDK, P64_RT (runtime objects and flags, rt.py), P64_SYSIMG
(the system's link files), P64_LIBS (directories for -l), P64_DEFS (as --defs).
"""
import os
import re
import shlex
import subprocess
import sys
import tempfile

E = os.environ
ARCH = E.get("P64_ARCH", "x64")
PDK = E["P64_PDK"]
RT = E["P64_RT"]
SYSIMG = E["P64_SYSIMG"]
sys.path.insert(0, os.path.join(PDK, "tools", "emitter"))
sys.dont_write_bytecode = True
import p64image as P64  # noqa: E402

CROSS = "aarch64-linux-gnu-" if ARCH == "arm64" else ""
LF = (["-m64"] if ARCH == "x64" else []) + [
    "-nostdlib", "-shared", "-Wl,-Bsymbolic", "-Wl,-z,noseparate-code", "-Wl,-z,max-page-size=4096", "-Wl,-z,norelro",
    "-Wl,-z,notext", "-Wl,--hash-style=sysv", "-Wl,--eh-frame-hdr", "-Wl,--gc-sections",
    "-Wl,-T," + os.path.join(PDK, "tools", "emitter", "lp64_image.ld")]
# the system libraries every program may use without naming them, in the order in which a name is looked up
SYSTEM = ["libc", "libm", "libpthread", "libdl", "pheeh", "euser", "efsrv", "hal", "bafl"]
# names every image has for itself: never exported, never imported
OWN = re.compile(r"^(_E32Dll|_E32Startup|_E32Dll_Body|_ZN3Dll\w+|_end|_edata|__bss_start|_init|_fini|__dso_handle|"
                 r"__unimpl_export|X64U_\w+|globalDestructorFunc)$")


def die(msg):
    print("p64ld: " + msg, file=sys.stderr)
    sys.exit(1)


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    if r.returncode:
        die("%s\n%s" % (" ".join(cmd[:3]), r.stderr[-6000:]))
    return r.stdout


def nm(elf, mode, weak=False):
    out = set()
    for l in run([CROSS + "nm", "-D", mode, elf]).splitlines():
        p = l.split()
        if mode == "--defined-only":
            if len(p) == 3 and p[1] in "TWRDBViu":
                out.add(p[2])
        elif p and (len(p) == 2 and p[0] in "wv") == weak:
            out.add(p[-1])
    return out


def expand(args):
    for a in args:
        if a.startswith("@") and os.path.isfile(a[1:]):
            yield from expand(shlex.split(open(a[1:]).read()))
        else:
            yield a


def provider(path):
    """X.dll -> (image name, ELF, names in ordinal order)"""
    if not os.path.isfile(path + ".elf"):
        die("no link file for " + path)
    return os.path.basename(path), path + ".elf", P64.read_def(path + ".lp64.def")


PLUGIN = ["qt_plugin_instance", "qt_plugin_query_metadata_v2"]


def stub(out, elf):
    """NAME.qtplugin beside the image, for \\resource\\qt6\\plugins\\KIND: the image's name and the plug-in's meta data"""
    at = [l.split() for l in subprocess.run([CROSS + "nm", "-S", elf], capture_output=True, text=True).stdout.splitlines()
          if l.endswith("qt_plugin_query_metadata_v2E2md")]
    if len(at) != 1:
        die(out + ": no meta data of a plug-in")
    a, n = int(at[0][0], 16), int(at[0][1], 16)
    for l in subprocess.run([CROSS + "readelf", "-lW", elf], capture_output=True, text=True).stdout.splitlines():
        f = l.split()
        if f[:1] == ["LOAD"] and int(f[2], 16) <= a < int(f[2], 16) + int(f[4], 16):
            data = open(elf, "rb").read()[int(f[1], 16) + a - int(f[2], 16):][:n]
            break
    if not data.startswith(b"QTMETADATA !"):
        die(out + ": meta data of a plug-in not understood")
    with open(os.path.splitext(out)[0] + ".qtplugin", "wb") as fh:
        fh.write(os.path.basename(out).encode() + b"\n" + data)


def main():
    exe = None
    out = None
    uid2, uid3, caps, heap, stack = 0, 0, None, None, None
    defs = E.get("P64_DEFS", "")
    inputs, libs, extra, dirs = [], [], [], [d for d in E.get("P64_LIBS", "").split(":") if d]
    it = iter(list(expand(sys.argv[1:])))
    nolibs = False
    for a in it:
        if a == "--exe":
            exe = True
        elif a == "--dll":
            exe = False
        elif a == "--uid3":
            uid3 = int(next(it), 0)
        elif a == "--uid2":
            uid2 = int(next(it), 0)
        elif a == "--caps":
            caps = int(next(it), 0)
        elif a == "--heap":
            heap = tuple(int(x, 0) for x in next(it).split(","))
        elif a == "--stack":
            stack = int(next(it), 0)
        elif a == "--defs":
            defs = next(it)
        elif a == "--no-runtime-libs":
            nolibs = True
        elif a == "-o":
            out = next(it)
        elif a.startswith("-L"):
            dirs.append(a[2:] or next(it))
        elif a.startswith("-l"):
            libs.append(a[2:])
            inputs.append(a)
        elif a.startswith("-Wl,--version-script") or a.startswith("-Wl,--dynamic-list"):
            die("symbol versions do not exist here: " + a)
        elif a in ("-Wl,--start-group", "-Wl,--end-group", "-Wl,--whole-archive", "-Wl,--no-whole-archive"):
            inputs.append(a)
        elif a.startswith("-u") or a.startswith("-Wl,-u,") or a.startswith("-Wl,--wrap=") or a.startswith("-Wl,--defsym"):
            extra.append(a)
        elif a in ("-Wl,--no-undefined", "-Wl,-z,defs", "-Wl,--as-needed", "-Wl,--gc-sections") or a.startswith("-Wl,-O"):
            continue                    # done anyway, or without a meaning here
        elif a.startswith("-Wl,"):
            die("unknown linker option " + a)
        elif a.startswith("-"):
            continue                    # compiler options CMake repeats on the link line
        else:
            inputs.append(a)
    if exe is None or not out:
        die("--dll or --exe, and -o")
    name = os.path.basename(out)
    if not uid3:
        for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "uids.tsv")):
            f = l.split("#")[0].split()
            if len(f) in (2, 3) and f[0] == os.path.splitext(name)[0]:
                uid3 = int(f[1], 0)
                caps = int(f[2], 0) if len(f) == 3 and caps is None else caps
    work = tempfile.mkdtemp(prefix="p64ld-")
    objs, provs = [], []

    def add_dll(path):
        if path not in [p[3] for p in provs]:
            provs.append((*provider(path), path))

    for i in inputs:
        if i.startswith("-l"):
            n = i[2:]
            if n in ("stdc++", "gcc", "gcc_s", "gcc_eh", "c", "m", "pthread", "dl", "rt"):
                continue
            for d in dirs + [SYSIMG]:
                if os.path.isfile(os.path.join(d, n + ".dll.elf")):
                    add_dll(os.path.join(d, n + ".dll"))
                    break
                if os.path.isfile(os.path.join(d, "lib" + n + ".a")):
                    objs.append(os.path.join(d, "lib" + n + ".a"))
                    break
            else:
                die("library not found: " + i)
        elif i.endswith(".dll"):
            add_dll(i)
        else:
            objs.append(i)
    if not nolibs:
        objs += [os.path.join(RT, "libphcompat.a")]
        rtl = os.path.join(E.get("P64_IMG", RT), "phestdcxx.dll")
        if name != "phestdcxx.dll" and os.path.isfile(rtl + ".elf"):
            add_dll(rtl)
        elif name != "phestdcxx.dll":
            objs += [os.path.join(RT, x) for x in ("libstdc++.a", "libemutls.a")]
    for s in SYSTEM:
        add_dll(os.path.join(SYSIMG, s + ".dll"))

    BODY = "_E32Dll" if E.get("P64_ARCH") == "arm64" else "_E32Dll_Body"          # port/toolchain/dll_end.cpp
    entry = "_E32Startup" if exe else "_E32Dll"
    rt = []
    if exe:
        rt = [os.path.join(RT, x) for x in ("rt_exe.o", "rt_crt0.o")] + ([] if nolibs else [os.path.join(RT, "exe_end.o")])
    else:
        o = os.path.join(work, "entry.o")
        flags = open(os.path.join(RT, "rt.flags")).read().split("\n")
        run([CROSS + "g++", *[f for f in flags if f], "-DDLL_UID3=0x%08x" % uid3, *([] if nolibs else ["-D%s=phq_system_dll_entry" % BODY]), "-c", open(os.path.join(RT, "rt.entry")).read().strip(), "-o", o])
        rt = [o, os.path.join(RT, "rt_dll_tls.o"), os.path.join(RT, "rt_dll_file.o")] + ([] if nolibs else [os.path.join(RT, "dll_end.o")])
    elf = out + ".elf"
    cmd = [CROSS + "g++", *LF, "-Wl,-soname," + name, "-Wl,-e," + entry, "-Wl,-u," + entry, *extra, *rt,
           "-Wl,--start-group", *objs, "-Wl,--end-group", "-Wl,--exclude-libs,libphcompat.a:libssl.a:libcrypto.a", *[p[1] for p in provs], "-lgcc", "-o", elf]
    if E.get("P64LD_MAP"):
        cmd.append("-Wl,-Map," + out + ".map")
    if E.get("P64LD_VERBOSE"):
        print(" ".join(cmd), file=sys.stderr)
    run(cmd)
    provided = set()
    for p in provs:
        provided |= {n for n in p[2] if n != "-" and not OWN.match(n)}
    und = sorted(nm(elf, "--undefined-only") - provided)
    if und:
        os.remove(elf)
        # ld's words, so that a build system and a reader find them
        die("%s: %d undefined\n%s" % (name, len(und), "\n".join("undefined reference to `%s'" % u for u in und)))
    # weak names nobody provides are 0 at run time; the image format has no such import, so the link fixes them to 0
    weak = sorted(nm(elf, "--undefined-only", True) - provided)
    if weak:
        run(cmd + ["-Wl,--defsym=%s=0" % w for w in weak])
        if E.get("P64LD_VERBOSE"):
            print("p64ld: weak, not provided: " + " ".join(weak), file=sys.stderr)
    exports = []
    if not exe:
        have = {n for n in nm(elf, "--defined-only") if not OWN.match(n)} - set(weak)
        frozen = os.path.join(defs, name + ".def") if defs else ""
        first = P64.read_def(frozen) if frozen and os.path.isfile(frozen) else []
        gone = [n for n in first if n != "-" and n not in have]
        if gone:
            print("p64ld: %s: %d frozen exports are gone: %s" % (name, len(gone), " ".join(gone[:8])), file=sys.stderr)
        exports = [n if n in have else "-" for n in first] + sorted(have - set(first))
        if PLUGIN[1] in have:       # a plug-in of Qt: its entry points are ordinals 1 and 2 (qlibrary_phorepoc.cpp)
            exports = [*PLUGIN, *[n for n in exports if n not in PLUGIN]]
    imports = [(p[0], ["-" if OWN.match(n) else n for n in p[2]]) for p in provs]
    if caps is None:            # a process loads only libraries that are trusted with all it may do itself: everything but TCB
        caps = 0 if exe else 0xffffe
    img = P64.build(elf, exports, entry, exe, uid2=uid2, uid3=uid3, imports=imports, caps=caps,
                    heap=heap if exe else None, stack=stack if exe else None)
    with open(out, "wb") as fh:
        fh.write(img)
    with open(out + ".lp64.def", "w", newline="\n") as fh:
        fh.write("\n".join(exports) + "\n")
    if exports[:2] == PLUGIN:
        stub(out, elf)
    subprocess.run(["rm", "-rf", work])


if __name__ == "__main__":
    main()
