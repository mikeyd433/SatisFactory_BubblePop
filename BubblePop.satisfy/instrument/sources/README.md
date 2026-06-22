# sources/ — original pop audio

The zones in the instrument maps reference these by filename.

| File | Status | Used by |
|---|---|---|
| `SinglePop.wav` | **provided** (committed) | `sample_map.json` (default: every key) + `sample_map.percolor.json` `zone_single` (G4/67) |
| `TriplePop.wav` | optional — add to enable per-colour | `sample_map.percolor.json` `zone_triple` (D4/62) |
| `BigPop.wav`    | optional — add to enable per-colour | `sample_map.percolor.json` `zone_big` (A3/57) |

`SinglePop.wav` is a procedural one-shot (mono, 48 kHz, root C4/60) — a pitched "bloop" with a
short transient. It's the **default** pop: with `sample_map.json` every bubble plays it, pitched
to its note (or at recorded C4 when `natural_pitch = 1`). Raise `sample_mix` (param 6) to hear it
blended with the synth core.

To get **per-colour** pops, drop in `TriplePop.wav` + `BigPop.wav` (mono recommended) and point
the project at `sample_map.percolor.json`.

Guidance:
- **Mono** — the engine sample layer plays mono; downmix for best results.
- Any importable format; conversion to `samples/*.flac` happens only at **Export Bundle**.
- These originals are project-only and lossless-kept; the bundle ships the transcoded FLAC instead.

> Note: the repo's root `.gitignore` excludes `*.wav` globally, but adds an exception for
> `BubblePop.satisfy/instrument/sources/*.wav` so the default pop ships with the package.
