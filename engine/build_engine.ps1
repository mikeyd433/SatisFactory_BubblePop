# Compile BubblePop engine.c -> engine.wasm (freestanding wasm32, ABI v2).
# Linker args are quoted because PowerShell parses a bare comma as an array operator.
$ErrorActionPreference = "Stop"
$clang = (Get-Command clang -ErrorAction SilentlyContinue).Source
if (-not $clang) { $clang = "C:\Program Files\LLVM\bin\clang.exe" }
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
& $clang --target=wasm32 -nostdlib -O2 "-Wl,--no-entry" "-Wl,--export-memory" `
    -o (Join-Path $here "engine.wasm") (Join-Path $here "engine.c")
if ($LASTEXITCODE -eq 0) { Write-Host "OK: $(Join-Path $here 'engine.wasm')" }
else { throw "clang failed ($LASTEXITCODE)" }
