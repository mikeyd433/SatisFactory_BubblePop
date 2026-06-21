# instrument/ - BubblePop sample layer

Authoring-form sample-maps (BUNDLE_SCHEMA_V2 section 3) for the editor to import. Import your
pops (BigPop.wav, TriplePop.wav, SinglePop.wav) -> editor transcodes to `samples/*.flac`.

- `sample_map.json`          - per-colour: SinglePop=note 67, TriplePop=62, BigPop=57.
- `sample_map.allsame.json`  - every bubble plays SinglePop (one zone, all keys).

Pitch is controlled by the **`natural_pitch` parameter (index 11)** - a live toggle:
- `natural_pitch = 0` (default): pitched-to-note (each colour transposes by note - root_note).
- `natural_pitch = 1`: natural - every pop at its recorded pitch (note only selects the sample).

Notes:
- The engine sample layer plays MONO; downmix the pops to mono for best results.
- Selection is by note only (engine never sees colour) - per-colour needs distinct notes.
- Raise `sample_mix` (param 6) to hear the samples; 1.0 = pure sample. See ../docs/SAMPLE_PALETTE.md.
