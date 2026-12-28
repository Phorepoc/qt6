# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# slot.py make FOLDER | put IMAGE N FILE -- (container) programs for a system that already runs: boot.sh puts files slot1.exe to slot6.exe with
# a mark on the disk, and "put" writes a program over one that has not been started yet, in place in the disk's image (it lies in one piece)
import sys

SIZE = 1 << 20


def mark(n):
    return (b"PHOREPOC-QT6-SLOT-%d-" % n) * 40


if sys.argv[1] == "make":
    for n in range(1, 7):
        with open("%s/slot%d.exe" % (sys.argv[2], n), "wb") as f:
            f.write(mark(n).ljust(SIZE, b"."))
else:
    img, n, name = sys.argv[2:]
    d = open(name, "rb").read()
    assert len(d) <= SIZE, "too large"
    with open(img, "r+b") as f:
        at = 0
        while True:
            f.seek(at)
            b = f.read(64 << 20)
            if not b:
                sys.exit("slot %s is not there any more" % n)
            i = b.find(mark(int(n)))
            if i >= 0:
                break
            at += (64 << 20) - 4096
        f.seek(at + i)
        f.write(d.ljust(SIZE, b"\0"))
    print("slot%s.exe at %d: %s" % (n, at + i, name))
