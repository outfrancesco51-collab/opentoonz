#!/bin/sh
# Build the FX kernel to WebAssembly with plain clang (no Emscripten needed:
# the kernel is freestanding — no libc, no libm, no imports).
# Requires: clang with wasm32 target + wasm-ld (LLVM >= 14).
set -eu
cd "$(dirname "$0")"
CXX="${CXX:-clang++}"
command -v "$CXX" >/dev/null || { echo "clang++ not found; install LLVM or set CXX" >&2; exit 1; }
"$CXX" --target=wasm32 -O3 -std=c++20 -nostdlib -fno-exceptions -fno-rtti \
  -Wl,--no-entry \
  -Wl,--export=fx_version -Wl,--export=fx_reset \
  -Wl,--export=fx_alloc -Wl,--export=fx_apply \
  -Wl,--export-memory \
  -Wl,--initial-memory=268435456 \
  -o fx_kernel.wasm fx_kernel.cpp
echo "built fx_kernel.wasm ($(wc -c < fx_kernel.wasm) bytes)"
