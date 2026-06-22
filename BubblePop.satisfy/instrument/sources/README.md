# sources/ — original pop audio (project-only)

Drop your **original** pop recordings here. The zones in `../sample_map.json` reference
these by filename:

| File | Used by | Note (per-colour map) |
|---|---|---|
| `BigPop.wav`    | `zone_big`    | A3 / note 57 |
| `TriplePop.wav` | `zone_triple` | D4 / note 62 |
| `SinglePop.wav` | `zone_single` (and every key in `sample_map.allsame.json`) | G4 / note 67 |

Guidance:
- **Mono** — the engine sample layer plays mono; downmix for best results.
- Any format the editor can import; conversion to `samples/*.flac` happens only at **Export Bundle**.
- These originals are **project-only** and lossless-kept; the bundle ships the transcoded FLAC instead.
- The sample layer is **off by default** (`sample_mix = 0.00`). Raise `sample_mix` to blend it in.

> Note: this repo's root `.gitignore` excludes `*.wav`, so audio dropped here is **not committed to git**.
> That is intentional — originals live with your working copy and are bundled by *Export Project* (zip),
> not tracked in source control.
