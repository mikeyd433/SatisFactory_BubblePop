# BubblePop - changes beyond the frozen spec

- **2026-06-21 - 12th parameter `natural_pitch`** (index 11, appended). Live toggle for the
  sample layer: 0 = pitched-to-note (default), 1 = natural recorded pitch. Extends the
  originally-frozen 11-param list to 12; indices 0-10 unchanged. User-authorized.
- **2026-06-21 - sample layer decoupled from the synth AD envelope** so samples play their
  full natural one-shot (the AD envelope shapes only the synth core).
- **2026-06-21 - looped sample zones now ring out under the AD envelope.** A `loop_mode`
  zone never ends on its own and gets no note-off (pops are percussive), so it previously
  rang forever and only freed via 32-voice stealing. Looped zones are now enveloped by
  `decay` and release the voice when the envelope decays. One-shot zones are unchanged
  (still play their full natural length). Forward loops also wrap at `loop_end` (was: end
  of sample).
