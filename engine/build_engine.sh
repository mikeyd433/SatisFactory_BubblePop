#!/usr/bin/env bash
# Compile BubblePop engine.c -> engine.wasm (freestanding wasm32, ABI v2).
# Cross-platform companion to build_engine.ps1 (Linux/macOS). Needs clang with
# the wasm32 target + wasm-ld (LLVM). engine.wasm is a build artifact (git-ignored).
#
#   bash engine/build_engine.sh        # or: CLANG=/path/to/clang bash engine/build_engine.sh
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
clang="${CLANG:-clang}"

if ! command -v "$clang" >/dev/null 2>&1; then
  echo "error: '$clang' not found. Install LLVM/clang (with the wasm32 target + wasm-ld)," >&2
  echo "       or point at it with: CLANG=/path/to/clang bash engine/build_engine.sh" >&2
  exit 1
fi

# engine.c is freestanding; wasm_builtins.c supplies the mem* shims clang lowers
# aggregate init to (dead-stripped when unused, so it's a no-op where not needed).
"$clang" --target=wasm32 -nostdlib -O2 -Wl,--no-entry -Wl,--export-memory \
  -o "$here/engine.wasm" "$here/engine.c" "$here/wasm_builtins.c"

echo "OK: $here/engine.wasm"
