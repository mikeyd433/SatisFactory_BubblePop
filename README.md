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
- `BubblePop.satisfy/`    -- the editable SatisFactory **editor project** assembled from the
  engine deliverable (drop the folder into the editor). See `docs/SATISFY_PROJECT.md`.
- `docs/SATISFY_FOR_PLUGIN_AUTHORS.md` -- the `.satisfy` project-file format this package follows.
- `schema/`               -- vendored SDK v2 JSON schemas + examples, and `validate_bubblepop.py`
  (dependency-free: `python3 schema/validate_bubblepop.py` verifies the package against them).
- `docs/sdk/`             -- the SDK contracts the package conforms to (project-file format,
  param protocol, schema reconciliation).

## Build + test (headless, no DAW)
```
pwsh engine/build_engine.ps1            # -> engine/engine.wasm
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

The editor project is now assembled in **`BubblePop.satisfy/`**: the engine lane
(`engine.wasm` + `parameters.json`), both UI workspaces (phone XY pad on pop_time/pop_depth +
bubble field; DAW visualizer region + knobs), the amp-reactive visualizer, control-map,
bus.json, and 6 factory presets. Drop the folder into the SatisFactory editor.

Every authored file is **validated against the SDK's v2 schemas** (vendored in `schema/`);
`python3 schema/validate_bubblepop.py` re-verifies the whole package (no npm needed).

A default `SinglePop.wav` ships with the package (every bubble plays it, pitched). Remaining
(in-editor, not engine work): optionally add `TriplePop`/`BigPop` for per-colour pops, import UI
skin art, and drop in the final visualizer model; then Export Bundle (flatten + transcode + sign)
and confirm audible in a DAW.
