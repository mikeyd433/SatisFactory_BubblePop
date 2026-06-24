# BubblePop - changes beyond the frozen spec

- **2026-06-24 - `parameters.json` flattened to the canonical bare array.** The SatisFactory
  contract (editor Import Engine, bundle, and the VST3 runtime parser) expects a top-level
  JSON array of `{ id, type, range, default }`; the file previously used a
  `{ schema_version, parameters: [...] }` wrapper, which the editor rejected on import.
  Dropped the wrapper and the per-param `assigned` annotation (consumed by nothing). The 12
  parameters and their order — the load-bearing engine contract — are unchanged.
- **2026-06-21 - 12th parameter `natural_pitch`** (index 11, appended). Live toggle for the
  sample layer: 0 = pitched-to-note (default), 1 = natural recorded pitch. Extends the
  originally-frozen 11-param list to 12; indices 0-10 unchanged. User-authorized.
- **2026-06-21 - sample layer decoupled from the synth AD envelope** so samples play their
  full natural one-shot (the AD envelope shapes only the synth core).
