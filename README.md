# BubblePop

The audio engine for **BubblePop**, the first custom instrument for the SatisFactory
ecosystem. A touch-native synth: bubbles drift across a screen and play a short, pitched,
one-shot "pop" voice when tapped (color -> note, size -> velocity).

This repo is the **engine deliverable only** -- `engine.wasm` (SatisFactory Engine ABI v2)
plus `parameters.json` (the knob list, in the exact order the engine reads them). The phone
UI, visualizer, control-map, presets, packaging and signing are authored elsewhere (the
SatisFactory editor + packaging tools); see `BubblePop_Spec.md`.

## Layout
- `engine/engine.c`       -- the DSP (freestanding C, compiled to wasm32, ABI v2)
- `engine/wasm_builtins.c` -- freestanding `mem*` shims for the `-nostdlib` build
- `engine/build_engine.ps1` / `engine/build_engine.sh` -- compile -> `engine.wasm` (Windows / Linux+macOS)
- `engine/check.ps1`      -- build + run the headless harness
- `parameters.json`       -- the 12-parameter contract (normalized 0..1, order is load-bearing)
- `starter/`              -- the authored UI/bundle, so BubblePop drops into the editor in one step
- `make_bundle.sh` / `make_bundle.ps1` -- **one shot**: build the engine, then zip a droppable bundle
- `pack_bundle.ps1`       -- pack an already-built engine into a droppable `synth_bundle/`
- `BubblePop_Spec.md`     -- the frozen spec

## Drop into the editor (one step)

One command builds the engine and zips a droppable bundle:

```
bash make_bundle.sh     # Linux / macOS  (needs clang w/ the wasm32 target + wasm-ld)
pwsh make_bundle.ps1    # Windows        (needs LLVM/clang)
# -> dist/BubblePop_bundle.zip
```

Then in the SatisFactory editor: **File ▸ Import Bundle (.zip)…** (or drag the
zip onto the window). It rebuilds a ready-to-edit project — engine, all 12
parameters, the bubble field, the XY pad on `pop_time`/`pop_depth`, the amp
meter + bus, and a Default preset. See [`starter/README.md`](starter/README.md).

*(Prefer the steps by hand? `build_engine.{sh,ps1}` then `pack_bundle.ps1`.)*

The starter is a minimal, spec-faithful layout to get playing fast; rework it in
the editor and Save as a `.satisfy` to make your master. (Prefer the classic
route? **File ▸ Import Engine** still takes `engine.wasm` + `parameters.json`
directly.)

## Build + test (headless, no DAW)
```
pwsh engine/build_engine.ps1            # -> engine/engine.wasm   (Linux/macOS: bash engine/build_engine.sh)
pwsh engine/check.ps1                   # build, then run the harness
```
The harness is `SatisFactoryBubblePopTests` in the sibling `SatisFactory_VST3` repo: it loads
`engine.wasm` through the real `WasmEngine` host plumbing and asserts the synth contract
(currently 37/37). Build that target once with CMake, then iterate with `check.ps1`.

## Status
Engine **feature-complete** against the spec: all 6 stages, all 11 parameters
(decay, brightness, character, pop_depth, pop_time, attack, sample_mix, vel_sense,
reverb_mix, reverb_size, level) -- synth core, FM character morph, brightness lowpass,
downward pop-blip, vel_sense dynamics, optional pitched sample layer, in-engine reverb,
and a peak-amplitude meter on output channel 0. 37/37 headless checks pass.

Next (not engine work): bring `engine.wasm` + `parameters.json` into the SatisFactory editor
to lay out the phone UI (XY pad on pop_depth/pop_time), bind the visualizer to the meter,
author control-map / bus.json / presets, then package + sign + confirm audible in a DAW.
