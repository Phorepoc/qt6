# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
"""sis.py --uid UID --name NAME --version A.B.C[-N] --out X.sis [--depends UID,A.B.C,NAME] [--sign DIR] HOST=TARGET...

One package from finished files, with the pdk's own writer (tools/emitter/sis.py). The pdk's make_sis.py makes packages of components of its
registry; the libraries of Qt are built by Qt's build and are none. What this adds: an image's file description has to name the capabilities
that are in its header, or the installer refuses it.

A HOST that ends with / stands for the whole folder. --sign makes a self-signed package with the key in DIR (made there when missing).
"""
import argparse
import os
import struct
import sys

sys.path[:0] = [os.path.join(os.environ["PHOREPOC_PDK"], "tools", "emitter"), os.path.join(os.environ["PHOREPOC_PDK"], "tools")]
import sis as SIS  # noqa: E402
from make_sis import check_targets  # noqa: E402


def version(text):
    """6.12.1-2 is 6.12.1 on the device: a package has three numbers, and they are Qt's. The installer takes the same version again."""
    return tuple(int(x) for x in text.partition("-")[0].split("."))


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--uid", type=lambda x: int(x, 0), required=True)
    ap.add_argument("--name", required=True)
    ap.add_argument("--version", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--depends", action="append", default=[])
    ap.add_argument("--sign")
    ap.add_argument("files", nargs="+")
    a = ap.parse_args()
    files = []
    for spec in a.files:
        host, _, target = spec.partition("=")
        if host.endswith("/"):
            hosts = sorted(os.path.join(d, f) for d, _, names in os.walk(host) for f in names)
            pairs = [(h, target.rstrip("/") + "/" + os.path.relpath(h, host).replace(os.sep, "/")) for h in hosts]
            if not pairs:
                sys.exit(f"sis.py: nothing in {host}")
        else:
            pairs = [(host, target)]
        for h, t in pairs:
            data = open(h, "rb").read()
            caps = struct.unpack_from("<I", data, 0x88)[0] if t.lower().endswith((".dll", ".exe")) else None
            files.append((data, t.replace("/", chr(92)), caps))
    check_targets(files)
    if len({t.lower() for _, t, _ in files}) != len(files):
        sys.exit("sis.py: a target twice")
    depends = [(int(u, 0), version(v), n) for u, v, n in (d.split(",", 2) for d in a.depends)]
    pkg = SIS.build_package(files, app_uid=a.uid, vendor="Phorepoc", app_name=a.name, version=version(a.version), dependencies=depends,
                            signer=SIS.make_dev_signer(a.sign) if a.sign else None)
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    open(a.out, "wb").write(pkg)
    print(f"{a.out}: {len(pkg)} bytes, {len(files)} files, {sum(len(d) for d, _, _ in files)} bytes installed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
