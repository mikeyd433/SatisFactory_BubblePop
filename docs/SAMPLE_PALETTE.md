# BubblePop - Sample Palette (design note)

**Status:** design. The **engine is already the playback end**; the selector UI is
SatisFactory editor / phone-app work (the color->note palette is phone-side per
BubblePop_Spec section 7 - not the engine).

## Goal
Add a per-bubble **sample** choice in the same place a bubble's **color -> note** is
chosen (the palette editor), plus an **"all bubbles the same sound"** option.

## Where each piece lives (write boundary)
| Piece | Owner |
|---|---|
| Palette editor: color -> note (existing) **+ sample (new column)** | phone-side / SatisFactory editor (spec section 7) |
| Sample content + `instrument/sample_map.json` (imports -> FLAC) | SatisFactory editor |
| Playback: note -> zone, pitched, blended by `sample_mix` | **engine.wasm (done)** |

The engine never sees colors - only `note_on(note, velocity)`. So color->sample is
**mediated by the note**: the editor compiles the palette into sample-map zones, and the
engine selects the zone by the incoming note.

## Per-color sounds
- Each palette row: color -> note (existing) + a chosen **sample**.
- Editor emits one **zone per used note**: `key_low = key_high = note`, `sample` = that
  color's file. `root_note` depends on the pitch choice:
  - **Natural pitch per color:** `root_note = note` -> transpose 0 -> sample plays as recorded.
  - **Pitched to the note:** `root_note` = a fixed reference -> sample transposes with the note.
- The engine picks the matching zone and plays that color's sample. **No engine change.**

### Constraint (important)
Per-color selection works **only if each color maps to a distinct note** (the normal
BubblePop setup). Two colors on the **same** note cannot choose **different** samples,
because the engine is told only the note. That would need a wire-contract change (e.g. a
MIDI channel per color) - **outside the frozen engine ABI**.

## "All bubbles the same sound"
- **As a palette/preset setting (recommended, trivial):** emit a sample-map with **one zone**,
  `key_low = 0`, `key_high = 127`, the chosen sample. Every pop uses it (still pitched per
  note). No engine change. Because the phone *is* the cartridge, flipping this re-authors the
  sample-map and takes effect on (re-)inject.
- **As a live performance toggle:** NOT supported. Params are frozen (no live sample-select)
  and the engine loads the sample-map once at init. A true live flip would need either a new
  "sample bank" parameter (unfreezing the 11-param contract) or a live sample-map reload.
  **Recommendation:** treat "all same" as a palette/preset choice, not a live knob. Flag here
  if a live toggle is a hard requirement.

## Notes
- All sample playback shares the single `sample_mix` (synth<->sample blend). For
  sample-forward bubbles, set `sample_mix` high.
- Bubble size -> velocity can also drive **velocity layers** (soft/hard sample per color) via
  per-zone velocity ranges - already supported.
- **Round-robin** variety per pop is **not** wired yet (engine takes the first matching zone);
  add `rr_group`/`rr_index` selection if per-pop variation is wanted.

## Engine status vs this feature
- Zone-by-key + velocity selection, pitch (root->note + SR conversion), `sample_mix`: **done.**
- Round-robin / choke / advanced loop modes: one-shot focus; round-robin is the main gap if needed.

## Update: `natural_pitch` parameter (added 2026-06-21, post-freeze)
A 12th parameter `natural_pitch` (index 11, appended; indices 0-10 unchanged) makes pitch a
**live toggle**, replacing the need for separate natural/pitched bundles:
- `0` (default) = pitched-to-note: each sample transposes by `note - root_note`.
- `1` = natural: every sample plays at its recorded pitch (note only selects the zone).
Engine reads it when a sample voice starts. One sample-map (roots at 60) serves both modes.
This intentionally extends the originally-frozen 11-parameter list to 12 (user-authorized).
