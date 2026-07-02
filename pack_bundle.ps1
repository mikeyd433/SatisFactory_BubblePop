# Assemble a droppable SatisFactory bundle for BubblePop and zip it, so you can
# drag ONE file into the editor (File > Import Bundle (.zip)) instead of
# importing the engine + instrument piece by piece.
#
#   pwsh engine/build_engine.ps1   # first: build engine/engine.wasm
#   pwsh pack_bundle.ps1           # -> dist/BubblePop_bundle.zip
#
# The authored UI + sections live in starter/ (committed). This script folds in
# the engine contract (parameters.json + engine.wasm) and the optional
# instrument layer, then zips the result at the bundle root.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$out  = Join-Path $root "synth_bundle"
$dist = Join-Path $root "dist"

# Clean output.
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Path $out | Out-Null

# 1) Authored UI + sections (the committed starter: phone_ui, daw_ui, bus.json,
#    manifest.json, presets, control_map). Drop the starter's own README.
Copy-Item (Join-Path $root "starter\*") $out -Recurse
Remove-Item (Join-Path $out "README.md") -ErrorAction SilentlyContinue

# 2) The frozen engine contract: parameters.json (verbatim) + engine.wasm (built).
Copy-Item (Join-Path $root "parameters.json") (Join-Path $out "parameters.json")
$wasm = Join-Path $root "engine\engine.wasm"
if (Test-Path $wasm) {
    Copy-Item $wasm (Join-Path $out "engine.wasm")
} else {
    Write-Warning "engine/engine.wasm not found - run 'pwsh engine/build_engine.ps1' first. Packing a content-only (non-runnable) bundle; import it, then File > Import Engine to add the wasm."
}

# 3) Optional instrument layer (sample-map + your FLAC pops in instrument/samples/).
$instMap = Join-Path $root "instrument\sample_map.json"
if (Test-Path $instMap) {
    $inst = Join-Path $out "instrument"
    New-Item -ItemType Directory -Path $inst | Out-Null
    Copy-Item $instMap (Join-Path $inst "sample_map.json")
    $samples = Join-Path $root "instrument\samples"
    if (Test-Path $samples) { Copy-Item $samples $inst -Recurse }
}

# 4) Zip at the bundle root (phone_ui/, daw_ui/, parameters.json, ... at top).
if (-not (Test-Path $dist)) { New-Item -ItemType Directory -Path $dist | Out-Null }
$zip = Join-Path $dist "BubblePop_bundle.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $out "*") -DestinationPath $zip

Write-Host "OK: $zip"
Write-Host "Drag it into the editor: File > Import Bundle (.zip)."
