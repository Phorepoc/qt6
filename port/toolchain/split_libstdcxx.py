#!/usr/bin/env python3
# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
"""split_libstdcxx.py libstdc++.a pheeh.def OUT.a [nm] -- libstdc++ for phestdcxx.dll: without the members whose names the system's exception
runtime (pheeh.dll) already exports. The process has one unwinder, one set of ABI type_info classes and one exception state. A member
that has names of both kinds is reported: it would define a name twice in the process."""
import subprocess
import sys

lib, defs, out = sys.argv[1:4]
cross = sys.argv[4] if len(sys.argv) > 4 else ""
have = {l.strip() for l in open(defs)}
members, cur = {}, None
for l in subprocess.run([cross + "nm", "--defined-only", lib], capture_output=True, text=True).stdout.splitlines():
    if l.endswith(".o:"):
        cur = l[:-1]
        members.setdefault(cur, set())
    elif l.strip():
        p = l.split()
        if len(p) == 3 and p[1] in "TDBRVWu":
            members[cur].add((p[2], p[1]))
drop, mixed = [], []
for m, s in members.items():
    strong = {n for n, k in s if k != "W"} or {n for n, _k in s}
    both = strong & have
    if m.startswith(("new_op", "del_op")):         # the port has its own operators: over malloc, and new throws (pheeh's return 0)
        continue
    if m in ("atexit_thread.o", "eh_globals.o") or (strong and both == strong):
        drop.append(m)
    elif both - {n for n in both if "concurrence_" in n}:
        mixed.append((m, sorted(both), sorted(strong - both)[:4]))
subprocess.run(["cp", lib, out], check=True)
subprocess.run([cross + "ar", "d", out, *drop], check=True)
print("left out (pheeh.dll has them):", " ".join(sorted(drop)))
for m, b, o in mixed:
    print("both kinds:", m, b[:6], "| only here:", o)
