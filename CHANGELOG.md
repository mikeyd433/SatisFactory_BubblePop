# BubblePop - changes beyond the frozen spec

- **2026-06-21 - 12th parameter `natural_pitch`** (index 11, appended). Live toggle for the
  sample layer: 0 = pitched-to-note (default), 1 = natural recorded pitch. Extends the
  originally-frozen 11-param list to 12; indices 0-10 unchanged. User-authorized.
- **2026-06-21 - sample layer decoupled from the synth AD envelope** so samples play their
  full natural one-shot (the AD envelope shapes only the synth core).
