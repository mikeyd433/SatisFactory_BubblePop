# sources/ — original pop audio

The zones in the instrument maps reference these by filename. All three are the
project's **real custom recordings**, downmixed to mono 48 kHz (the engine sample
layer plays mono).

| File | Status | Used by |
|---|---|---|
| `SinglePop.wav` | provided (real) | `sample_map.json` `zone_single` (G4/67) · `sample_map.allkey.json` (every key) |
| `TriplePop.wav` | provided (real) | `sample_map.json` `zone_triple` (D4/62) |
| `BigPop.wav`    | provided (real) | `sample_map.json` `zone_big` (A3/57) |

**Active map — `sample_map.json` (per-colour).** Each pop sits on its own note, so the
phone palette's colours pick which pop a bubble plays: BigPop→A3/57, TriplePop→D4/62,
SinglePop→G4/67. With `natural_pitch = 0` (default) each plays pitched by `note − root`
(root 60); with `natural_pitch = 1` each plays at its recorded pitch. Raise `sample_mix`
(param 6) to bring the samples in over the synth core (the `Sample Pops (Natural)` preset
does this).

**Alternative — `sample_map.allkey.json`.** One zone: every bubble plays `SinglePop`,
pitched to its note. Point the project at this map for a single-sound BubblePop.

Guidance:
- **Mono** — the engine sample layer plays mono; these are already downmixed.
- Any importable format; conversion to `samples/*.flac` happens only at **Export Bundle**.
- These originals are project-only and lossless-kept; the bundle ships the transcoded FLAC.

> The repo's root `.gitignore` excludes `*.wav` globally but adds an exception for
> `BubblePop.satisfy/instrument/sources/*.wav`, so the custom pops ship with the package.
