# BubblePop headless loop: compile engine.c -> engine.wasm, then run the harness.
# Iterate: edit engine.c -> run this. (No CMake rebuild needed for engine changes;
# the harness loads engine.wasm at runtime. Rebuild the SatisFactoryBubblePopTests
# target only when bubblepop_tests.cpp changes.)
$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
& "$here\build_engine.ps1"
$exe = "C:\dev\SatisFactory_VST3\build\SatisFactoryBubblePopTests_artefacts\Debug\SatisFactoryBubblePopTests.exe"
if (-not (Test-Path $exe)) { throw "harness not built; build the SatisFactoryBubblePopTests CMake target once" }
& $exe
exit $LASTEXITCODE
