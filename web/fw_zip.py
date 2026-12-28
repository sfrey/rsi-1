#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The firmware as the page carries it: a zip that holds rsi-fm1.fwsc and nothing else -> build/rsi-fm1.zip

The page unpacks it and saves the .fwsc. Claude's viewer saves only some file types: .zip is one, .fwsc is not."""
import pathlib, re, zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
VERSION = re.search(r'^VERSION = "([^"]+)"', (ROOT / "tools/build.py").read_text(), re.M).group(1).strip()


def pack():
    out, fwsc = ROOT / "build/rsi-fm1.zip", ROOT / "build/rsi-fm1.fwsc"
    if not fwsc.exists():
        fwsc = ROOT / "download/rsi-fm1.fwsc"
    with zipfile.ZipFile(out, "w") as z:
        info = zipfile.ZipInfo("rsi-fm1.fwsc", (2026, 1, 1, 0, 0, 0))
        info.external_attr = 0o644 << 16
        z.writestr(info, fwsc.read_bytes(), zipfile.ZIP_DEFLATED, 9)
    return out.read_bytes()


if __name__ == "__main__":
    print("rsi-fm1.zip", len(pack()), "B, version", VERSION)
