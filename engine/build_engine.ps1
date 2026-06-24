# Compile BubblePop engine.c -> engine.wasm (freestanding wasm32, ABI v2).
# Linker args are quoted because PowerShell parses a bare comma as an array operator.
# -mbulk-memory lowers the compiler's implicit memset/memcpy (struct/array zeroing
# at -O2) to wasm memory.fill/memory.copy instead of an undefined libc import, so the
# build is reproducible on Linux/macOS clang too (Wasmtime + Node both support it).
$ErrorActionPreference = "Stop"
$clang = (Get-Command clang -ErrorAction SilentlyContinue).Source
if (-not $clang) { $clang = "C:\Program Files\LLVM\bin\clang.exe" }
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
& $clang --target=wasm32 -nostdlib -O2 -mbulk-memory "-Wl,--no-entry" "-Wl,--export-memory" `
    -o (Join-Path $here "engine.wasm") (Join-Path $here "engine.c")
if ($LASTEXITCODE -eq 0) { Write-Host "OK: $(Join-Path $here 'engine.wasm')" }
else { throw "clang failed ($LASTEXITCODE)" }
