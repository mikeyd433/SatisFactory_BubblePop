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
- `engine/build_engine.ps1` -- compile engine.c -> engine.wasm (needs LLVM/clang)
- `engine/check.ps1`      -- build + run the headless harness
- `parameters.json`       -- the 12-parameter contract (normalized 0..1, order is load-bearing)
- `BubblePop_Spec.md`     -- the frozen spec

## Build + test (headless, no DAW)
```
pwsh engine/build_engine.ps1            # -> engine/engine.wasm
pwsh engine/check.ps1                   # build, then run the harness
```
The harness is `SatisFactoryBubblePopTests` in the sibling `SatisFactory_VST3` repo: it loads
`engine.wasm` through the real `WasmEngine` host plumbing and asserts the synth contract
(currently 37/37). Build that target once with CMake, then iterate with `check.ps1`.

## Status
Engine **feature-complete** against the spec: all 6 stages, all 12 parameters
(decay, brightness, character, pop_depth, pop_time, attack, sample_mix, vel_sense,
reverb_mix, reverb_size, level, natural_pitch) -- synth core, FM character morph,
brightness lowpass, downward pop-blip, vel_sense dynamics, optional pitched sample layer
(with a live natural/pitched toggle), in-engine reverb, and a peak-amplitude meter on
output channel 0. (`natural_pitch`, index 11, was appended post-freeze -- see CHANGELOG.)

Next (not engine work): bring `engine.wasm` + `parameters.json` into the SatisFactory editor
to lay out the phone UI (XY pad on pop_depth/pop_time), bind the visualizer to the meter,
author control-map / bus.json / presets, then package + sign + confirm audible in a DAW.
