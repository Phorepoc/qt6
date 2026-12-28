# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# qmp.py SOCKET tap X Y | key NAME... | hold NAME SECONDS | text TEXT | shot FILE.png | quit -- (container) input and pictures of the emulator
# that emu.sh runs. X and Y count the pixels of its 360 x 720 screen, NAME is a QEMU key name (f10, ret, down ...)
import json
import socket
import sys
import time

W, H = 360, 720
NAMES = {" ": "spc", "\\": "less", ".": "dot", ",": "comma", "-": "minus", "=": "equal", "/": "slash", ":": ("shift", "semicolon"),
         ";": "semicolon", "_": ("shift", "minus"), "\n": "ret"}

s = socket.socket(socket.AF_UNIX)
s.connect(sys.argv[1])
f = s.makefile("rw", encoding="utf-8")
f.readline()


def cmd(name, **a):
    f.write(json.dumps({"execute": name, "arguments": a}) + "\n")
    f.flush()
    while True:
        r = json.loads(f.readline())
        if "event" in r:
            continue
        if "error" in r:
            sys.exit("qmp: " + r["error"]["desc"])
        return r["return"]


def events(*e):
    cmd("input-send-event", events=list(e))


def key(names, t=0.08):
    names = (names,) if isinstance(names, str) else names
    for n in names:
        events({"type": "key", "data": {"down": True, "key": {"type": "qcode", "data": n}}})
        time.sleep(0.03)
    time.sleep(t)
    for n in reversed(names):
        events({"type": "key", "data": {"down": False, "key": {"type": "qcode", "data": n}}})
    time.sleep(0.12)


def button(down):
    events({"type": "btn", "data": {"down": down, "button": "left"}})


cmd("qmp_capabilities")
op, a = sys.argv[2], sys.argv[3:]
if op == "tap":
    events({"type": "abs", "data": {"axis": "x", "value": int(a[0]) * 32767 // W}}, {"type": "abs", "data": {"axis": "y", "value": int(a[1]) * 32767 // H}})
    button(True)
    time.sleep(0.15)
    button(False)
elif op == "key":
    for n in a:
        key(n)
elif op == "hold":
    key(a[0], float(a[1]))
elif op == "text":
    for c in a[0]:
        key(NAMES.get(c) or (("shift", c.lower()) if c.isupper() else c))
elif op == "shot":
    cmd("screendump", filename=a[0], format="png")
elif op == "quit":
    cmd("quit")
else:
    sys.exit("qmp.py: unknown command " + op)
