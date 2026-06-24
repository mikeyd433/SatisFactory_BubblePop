# BubblePop - changes beyond the frozen spec

- **2026-06-24 - canonical `BubblePop.satisfy` lands in this repo with the real pops.**
  Adopted the fully-authored editor project (phone UI, filmstrip knobs, palette, presets,
  `bubble.glb` visualizer) and brought in the real custom recordings (BigPop/TriplePop/
  SinglePop, mono 48 kHz under `instrument/sources/`, shipped via a `.gitignore` exception).
  Active `sample_map.json` is per-colour over all six palette notes (3 distinct samples);
  added `sample_map.allkey.json` (one-sound) alternative. Fixed the project's
  `engine/parameters.json` to the editor's bare-array form (was wrapped, wouldn't load);
  dropped the stale-format `control_map.json` (auto-derived at export). Verified audible via
  the SDK offline renderer ("sampler, 6 zones") and all sections schema-valid.

- **2026-06-24 - brought into the SDK as `examples/BubblePop.satisfy`** (authoring project:
  built `engine.wasm` + bare-array `parameters.json` + a first-draft phone UI). Synth-core
  first sound auditioned via the SDK offline renderer. Added a cross-platform
  `engine/build_engine.sh` and `-mbulk-memory` to both build scripts so `engine.wasm` builds
  byte-identically on Linux/macOS as well as Windows.

- **2026-06-21 - 12th parameter `natural_pitch`** (index 11, appended). Live toggle for the
  sample layer: 0 = pitched-to-note (default), 1 = natural recorded pitch. Extends the
  originally-frozen 11-param list to 12; indices 0-10 unchanged. User-authorized.
- **2026-06-21 - sample layer decoupled from the synth AD envelope** so samples play their
  full natural one-shot (the AD envelope shapes only the synth core).
