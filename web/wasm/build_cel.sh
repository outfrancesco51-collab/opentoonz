#!/bin/sh
# Build cel_kernel.wasm next to this script. JS fallback: web/js/celbrush.js
set -e
cd "$(dirname "$0")"
if command -v emcc >/dev/null; then
  emcc -O3 -std=c++17 cel_kernel.cpp -o cel_kernel.wasm \
    -sEXPORTED_FUNCTIONS=_cel_threshold,_cel_fill -sALLOW_MEMORY_GROWTH=1 --no-entry
else
  clang++ --target=wasm32 -O3 -std=c++17 -nostdlib -Wl,--no-entry \
    -Wl,--export=cel_threshold -Wl,--export=cel_fill cel_kernel.cpp -o cel_kernel.wasm
fi
ls -l cel_kernel.wasm
