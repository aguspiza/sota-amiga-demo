#!/bin/bash
# build.sh -- pack the assets and shaders and compile everything into sota512.exe (Windows x64, at most 512 KB).
# Extra arguments go to gcc: tests build their harness with "build.sh OUT SRC -mconsole".
set -euo pipefail
cd "$(dirname "$0")"
OUT="${1:-sota512.exe}" SRC="${2:-src/main.c}"
shift $(($# < 2 ? $# : 2))
mkdir -p build
python tools/pack.py build/data.bin assets/*.mod assets/*.bin src/shaders/*.glsl
gcc -std=gnu11 -O2 -Wall -Wextra -s -mwindows -fno-asynchronous-unwind-tables \
    -DDATA_BIN='"build/data.bin"' "$@" -o "$OUT" "$SRC" -lopengl32 -lgdi32 -luser32 -lwinmm -lcabinet -lm
SIZE=$(wc -c < "$OUT")
echo "$OUT: $SIZE bytes of 524288"
[ "$SRC" != src/main.c ] || [ "$SIZE" -le 524288 ]
