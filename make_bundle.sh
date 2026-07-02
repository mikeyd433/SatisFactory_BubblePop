#!/usr/bin/env bash
# One shot: build engine.wasm, then assemble + zip a droppable synth_bundle, so
# you can drag ONE file into the editor (File > Import Bundle (.zip)).
# Cross-platform companion to pack_bundle.ps1 (which packs an already-built engine).
#
#   bash make_bundle.sh        # -> dist/BubblePop_bundle.zip
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# 1) Build the engine (freestanding wasm32).
bash "$root/engine/build_engine.sh"

# 2) Assemble the bundle root: authored starter + the engine contract + optional
#    instrument layer.
out="$root/synth_bundle"
dist="$root/dist"
rm -rf "$out"
mkdir -p "$out"
cp -R "$root/starter/." "$out/"
rm -f "$out/README.md"                                   # the starter's own doc
cp "$root/parameters.json" "$out/parameters.json"
cp "$root/engine/engine.wasm" "$out/engine.wasm"
if [ -f "$root/instrument/sample_map.json" ]; then
  mkdir -p "$out/instrument"
  cp "$root/instrument/sample_map.json" "$out/instrument/sample_map.json"
  [ -d "$root/instrument/samples" ] && cp -R "$root/instrument/samples" "$out/instrument/"
fi

# 3) Zip at the bundle root (phone_ui/, daw_ui/, parameters.json, ... at top).
mkdir -p "$dist"
zip_path="$dist/BubblePop_bundle.zip"
rm -f "$zip_path"
if command -v zip >/dev/null 2>&1; then
  ( cd "$out" && zip -qr "$zip_path" . )
else
  # Fallback: Python's zipfile (no external zip tool needed).
  python3 - "$out" "$zip_path" <<'PY'
import os, sys, zipfile
src, dst = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED) as z:
    for dirpath, _, files in os.walk(src):
        for f in files:
            full = os.path.join(dirpath, f)
            z.write(full, os.path.relpath(full, src))
PY
fi

echo "OK: $zip_path"
echo "Drag it into the editor: File > Import Bundle (.zip)."
