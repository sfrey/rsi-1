#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Run ./build.sh first: the page carries the firmware as a download.
# The engine as WebAssembly, placed into web/index.html -> build/rsi-1.html (one file, works offline)
set -e
cd "$(dirname "$0")/.."
mkdir -p build
clang --target=wasm32 -O2 -nostdlib -Wall -Wno-unused-function -Wno-unused-variable -Ifirmware/src -Ifirmware/gen \
  -Wl,--no-entry -Wl,--initial-memory=1048576 -Wl,-z,stack-size=65536 -o build/rsi.wasm web/rsi_web.c
python3 - <<'P'
import base64, pathlib, sys
sys.path.insert(0, "web"); sys.dont_write_bytecode = True
import fw_zip
z = fw_zip.pack()
w = base64.b64encode(pathlib.Path("build/rsi.wasm").read_bytes()).decode()
h = pathlib.Path("web/index.html")
if h.exists():
    pathlib.Path("build/rsi-1.html").write_text(h.read_text().replace("@@WASM@@", w).replace("@@FW@@", base64.b64encode(z).decode())
        .replace("@@FWVER@@", fw_zip.VERSION).replace("@@LAME@@", pathlib.Path("web/vendor/lame.min.js").read_text()))
print("wasm", len(w) * 3 // 4, "B")
P
