# BubblePop - changes beyond the frozen spec

- **2026-06-22 - ABI: `sf_note_off` aligned to 2-arg `(note, frameOffset)`.** Was 3-arg
  `(note, velocity, frameOffset)`; note-off carries no velocity, so this matches the VST3
  host's call convention and BubblePop_Spec §2 (`note_off(note)`). A strict (Wasmtime-typed)
  host calling 2-arg against the old 3-arg export would trap. Behavior unchanged - note-off is
  ignored (percussive one-shot). `engine.wasm` rebuilt (sha256 4fddedc0…).

- **2026-06-21 - 12th parameter `natural_pitch`** (index 11, appended). Live toggle for the
  sample layer: 0 = pitched-to-note (default), 1 = natural recorded pitch. Extends the
  originally-frozen 11-param list to 12; indices 0-10 unchanged. User-authorized.
- **2026-06-21 - sample layer decoupled from the synth AD envelope** so samples play their
  full natural one-shot (the AD envelope shapes only the synth core).
