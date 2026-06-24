# BubblePop - changes beyond the frozen spec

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
