#!/bin/bash
# build.sh -- compile the Blood program to WebAssembly and pack it with its data into sota512.html (at most 512 KB).
# Needs Blood 0.0.26, clang and a wasm-ld of the same version (msys2: mingw-w64-x86_64-clang and -lld), and Python with Pillow.
set -euo pipefail
cd "$(dirname "$0")"
OUT="${1:-../sota512.html}"
export PATH="$HOME/.local/blood-0.0.26/bin:$PATH:/c/msys64/mingw64/bin" BLOOD_WASM_LD="${BLOOD_WASM_LD:-C:/msys64/mingw64/bin/wasm-ld.exe}"
mkdir -p ../build/web
python pack.py data ../build/web/data.bin &
blood build page --target wasm32-unknown-unknown --emit cdylib --opt s -o ../build/web/sota.wasm
wait $!
python pack.py page "$OUT" shell.html ../build/web/sota.wasm ../build/web/data.bin
