# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
"""notices.py SRC OUT -- the notices and licence texts of the third-party code inside the Qt modules the package has, from Qt's own
qt_attribution.json files (SRC = the folder with qtbase, qtsvg, qtdeclarative). A licence text that several parts share is written once.

A part that is not compiled for Phorepoc OS is left out (NOT below); a new one is taken, so that none is forgotten after an update."""
import json
import os
import sys

NOT = ("3rdparty/android", "3rdparty/D3D12MemoryAllocator", "3rdparty/gradle", "3rdparty/pixman", "3rdparty/sqlite", "3rdparty/VulkanMemoryAllocator",
       "3rdparty/wasm", "3rdparty/wayland", "3rdparty/wintab", "3rdparty/xcb", "src/dbus", "gui/vulkan", "platforms/cocoa", "src/testinternal",
       "src/testlib", "quickcontrols/material")


def main() -> int:
    src, out = sys.argv[1], sys.argv[2]
    parts, texts = [], {}
    for module in ("qtbase", "qtsvg", "qtdeclarative"):
        for d, _, names in sorted(os.walk(os.path.join(src, module, "src"))):
            rel = os.path.relpath(d, src).replace(os.sep, "/")
            if "qt_attribution.json" not in names or any(n in rel for n in NOT):
                continue
            entries = json.load(open(os.path.join(d, "qt_attribution.json"), encoding="utf-8"), strict=False)
            for e in entries if isinstance(entries, list) else [entries]:
                if "libs" not in e.get("QtParts", ["libs"]):
                    continue
                files = e.get("LicenseFiles") or ([e["LicenseFile"]] if e.get("LicenseFile") else [])
                found = []
                for f in files:
                    text = open(os.path.join(d, f), encoding="utf-8", errors="replace").read().strip()
                    found.append(texts.setdefault(text, len(texts) + 1))
                if not files:       # only the name of the licence: Qt's folder LICENSES has the text
                    for i in e.get("LicenseId", "").replace("(", " ").replace(")", " ").split():
                        p = os.path.join(src, module, "LICENSES", i + ".txt")
                        if os.path.isfile(p):
                            found.append(texts.setdefault(open(p, encoding="utf-8", errors="replace").read().strip(), len(texts) + 1))
                if not found:
                    sys.exit(f"notices.py: no licence text for {rel}: {e.get('Name')}")
                c = e.get("Copyright", "")
                parts.append((module, e.get("Name", ""), e.get("Version", ""), e.get("QtUsage", ""), e.get("License", ""),
                              c if isinstance(c, str) else "\n".join(c), sorted(set(found))))
    with open(out, "w", encoding="utf-8", newline="\n") as o:
        o.write("Third-party code inside the libraries of Qt, taken from Qt's own lists. The numbers point to the licence texts below.\n")
        for module, name, version, usage, licence, who, nums in parts:
            o.write(f"\n{name} {version}".rstrip() + f" ({module})\n{usage}\nLicence: {licence}: text {', '.join(map(str, nums))}\n{who.strip()}\n")
        for text, n in texts.items():
            o.write(f"\n{'=' * 78}\nText {n}\n{'=' * 78}\n\n{text}\n")
    print(f"{out}: {len(parts)} parts, {len(texts)} texts, {os.path.getsize(out)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
