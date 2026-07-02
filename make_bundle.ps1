# One shot (Windows): build engine.wasm, then pack + zip the droppable bundle.
#   pwsh make_bundle.ps1   # -> dist/BubblePop_bundle.zip
# Drag it into the editor: File > Import Bundle (.zip).
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
& (Join-Path $root "engine\build_engine.ps1")
& (Join-Path $root "pack_bundle.ps1")
