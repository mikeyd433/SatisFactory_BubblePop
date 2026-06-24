#!/usr/bin/env bash
# Compile BubblePop engine.c -> engine.wasm (freestanding wasm32, ABI v2).
# Cross-platform sibling of build_engine.ps1 — requires clang with the wasm32
# target + wasm-ld (LLVM). No libc/libm is used.
#
# -mbulk-memory lowers the compiler's implicit memset/memcpy (struct/array
# zeroing at -O2) to wasm memory.fill/memory.copy instead of an undefined libc
# import, so this links without a freestanding memset (Wasmtime + Node both
# support bulk-memory).
set -euo pipefail
cd "$(dirname "$0")"

clang --target=wasm32 -nostdlib -O2 -mbulk-memory \
  -Wl,--no-entry -Wl,--export-memory \
  -o engine.wasm engine.c

echo "built engine.wasm ($(wc -c < engine.wasm) bytes)"
