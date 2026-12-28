# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
import re,sys
m=[]
for l in open(sys.argv[1],errors="replace"):
    g=re.search(r"ROM (\S+) code 0x0*([0-9a-f]+)",l)
    if g: m.append((int(g.group(2),16),g.group(1)))
m.sort()
for a in sys.argv[2:]:
    a=int(a,16); b=[x for x in m if x[0]<=a]
    print(hex(a), b[-1][1] if b else "?", hex(a-b[-1][0]) if b else "")
