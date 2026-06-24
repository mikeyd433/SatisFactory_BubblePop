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
- `engine/build_engine.ps1` -- compile engine.c -> engine.wasm, Windows (needs LLVM/clang)
- `engine/build_engine.sh`  -- compile engine.c -> engine.wasm, Linux/macOS (needs LLVM/clang)
- `engine/check.ps1`      -- build + run the headless harness
- `parameters.json`       -- the 12-parameter contract (normalized 0..1, order is load-bearing)
- `BubblePop_Spec.md`     -- the frozen spec

## Build + test (headless, no DAW)
```
pwsh engine/build_engine.ps1            # -> engine/engine.wasm   (Windows)
bash engine/build_engine.sh             # -> engine/engine.wasm   (Linux/macOS)
pwsh engine/check.ps1                   # build, then run the harness
```
Both build scripts pass `-mbulk-memory` so the compiler's implicit `memset`/`memcpy`
lower to wasm `memory.fill`/`memory.copy` (no freestanding libc needed); they produce a
byte-identical `engine.wasm` on every platform.
The harness is `SatisFactoryBubblePopTests` in the sibling `SatisFactory_VST3` repo: it loads
`engine.wasm` through the real `WasmEngine` host plumbing and asserts the synth contract
(currently 37/37). Build that target once with CMake, then iterate with `check.ps1`.

## Status
Engine **feature-complete** against the spec: all 6 stages, all 11 parameters
(decay, brightness, character, pop_depth, pop_time, attack, sample_mix, vel_sense,
reverb_mix, reverb_size, level) -- synth core, FM character morph, brightness lowpass,
downward pop-blip, vel_sense dynamics, optional pitched sample layer, in-engine reverb,
and a peak-amplitude meter on output channel 0. 37/37 headless checks pass.

**The authoring project lives here: [`BubblePop.satisfy/`](BubblePop.satisfy/).** Open that
folder in the SatisFactory editor. It carries the full instrument: the engine + 12-param
contract, the phone UI (bubble field + XY pad + meter + filmstrip knobs + palette), a passive
DAW visualizer bound to a `bubble.glb` model, factory presets, and the **custom pop samples**
(`instrument/sources/{Big,Triple,Single}Pop.wav`, mono 48 kHz). The active `sample_map.json`
is per-colour: every palette colour pops a real sample (low→BigPop, mid→TriplePop,
high→SinglePop); `sample_map.allkey.json` is the one-sound-everywhere alternative. Auditioned
via the SDK's offline renderer (`tools/render_bundle.mjs` loads it as "sampler, 6 zones").

Next (in the editor): refine the palette/emitter and presets, then Export Signed Cartridge.
