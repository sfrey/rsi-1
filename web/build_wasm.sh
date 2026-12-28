#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The page carries the firmware as a download: run ./build.sh first, or it takes the copy in download/.
# The engine as WebAssembly, placed into web/index.html -> build/rsi-1.html (one file, works offline)
set -e
cd "$(dirname "$0")/.."
mkdir -p build
clang --target=wasm32 -O2 -nostdlib -Wall -Wno-unused-function -Wno-unused-variable -Ifirmware/src -Ifirmware/gen \
  -Wl,--no-entry -Wl,--initial-memory=1048576 -Wl,-z,stack-size=65536 -o build/rsi.wasm web/rsi_web.c
python3 web/build_page.py
