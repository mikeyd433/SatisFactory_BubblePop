# SatisFactory Instrument Spec — **BubblePop**

**Status:** parameter list **FROZEN** (2026-06-20). Engine unbuilt. First instrument into the editor SDK.
**Type:** Engine ABI **v2** hybrid instrument — synth core + optional pitched sample layer, in-engine
reverb, one amplitude meter channel.

---

## 1. Concept & boundary

BubblePop is a touch-native instrument. Bubbles spawn from a point on a screen edge, drift, and play a
note when tapped (popped). Each bubble carries a color that maps to a note. Bubbles that aren't tapped
time out and vanish **silently**.

Two layers, strictly separated:

- **Engine (this spec, `engine.wasm`):** the *pop voice* only. Plays a short, pitched, one-shot voice
  when it receives a note. Hybrid synth + optional sample, plus a built-in reverb and one amplitude meter.
- **Bubble field (SatisFactory + `sf_render` + phone app — NOT this spec):** spawning, drift, the
  color→note palette, spawn rate, auto-pop timeout, the palette editor window, the rate slider, the
  timeout setting, and the XY pad. This is a **new phone-side interactive subsystem** — no existing
  element type covers a spawning bubble field.

The engine never spawns, never knows a bubble's color, never knows about timeouts. It only plays notes.

---

## 2. Phone ↔ engine contract

| Event | Wire | Engine response |
|---|---|---|
| Bubble popped (tap) | `note_on(note, velocity)` → `note_off(note)` | one-shot pop, pitched to `note`, gain/brightness scaled by `velocity`; `note_off` **ignored** (percussive) |
| Bubble times out (no tap) | nothing sent | engine hears nothing — silence is free |
| Spawn rate / point / palette / timeout | phone-local | engine uninvolved |

- `note` comes from the popped bubble's color, via the phone-side palette.
- `velocity` is derived phone-side from bubble **size** (bigger = harder).
- The pop is one-shot: it triggers, rings out per `decay`, and self-terminates. `note_off` is accepted
  but ignored.

---

## 3. Parameters (FROZEN — order is load-bearing)

All values are normalized `0..1` in the ABI v2 param region (`sf_param_base()`); the engine maps each to
the real range in the last column. Velocity is **per-note**, not a parameter.

| idx | id | default | real range / meaning |
|----|----|----|----|
| 0 | `decay` | 0.40 | ring-out time, ~20 ms → 3 s (exponential) |
| 1 | `brightness` | 0.55 | spectral tilt / lowpass on the synth core |
| 2 | `character` | 0.30 | pure sine → inharmonic bell (FM ratio/index morph) |
| 3 | `pop_depth` | 0.35 | downward pitch-blip depth, 0 → ~12 semitones — **XY pad axis** |
| 4 | `pop_time` | 0.30 | pitch-blip glide time, ~5 → 300 ms — **XY pad axis** |
| 5 | `attack` | 0.05 | softens the transient; 0 = instant |
| 6 | `sample_mix` | 0.00 | blend synth ↔ optional pop sample; 0 = synth only |
| 7 | `vel_sense` | 0.50 | bubble-size velocity → brightness (+ a touch of gain) |
| 8 | `reverb_mix` | 0.22 | dry/wet send into the built-in reverb |
| 9 | `reverb_size` | 0.50 | reverb decay / room size |
| 10 | `level` | 0.80 | master output gain |

`pop_depth` + `pop_time` are designed as the two axes of a `phone_ui` XY pad. Suggested mapping (set in
the editor, not here): **X = `pop_time`** (left→right = snappy→slow), **Y = `pop_depth`** (up = bigger
bloop).

---

## 4. Engine behavior

**Voice model — hybrid, per voice:**
- **Synth core:** oscillator whose timbre morphs with `character` (pure sine → inharmonic bell via FM
  ratio/index), a `brightness` lowpass, and a decay/attack amplitude envelope (`decay`, `attack`).
- **Pitch blip:** a downward pitch transient at note start — depth `pop_depth`, glide time `pop_time` —
  the "bloop" character.
- **Optional sample layer:** standard sample-map zones (ABI v2 §4), **pitched to the note**, mixed in via
  `sample_mix`. With no samples authored, the layer is inert and `sample_mix` has no effect.
- **Pitch:** both layers transpose to the incoming MIDI note.
- **Velocity:** `vel→gain` is always on; `vel_sense` adds `vel→brightness`.
- **Polyphony:** 32 voices, oldest-steal when full.
- **Reverb:** in-engine (no audio in the shell). `reverb_mix` (dry/wet) + `reverb_size` (decay). All
  reverb buffers preallocated in `sf_init`.
- **Meter:** one output channel, index 0 = peak `|output|` per block → named in `bus.json` for the
  visualizer.

**ABI surface (v2):**
- Required: `memory`, `sf_abi_version` (=2), `sf_init`, `sf_param_base`, `sf_input_base`,
  `sf_output_base`, `sf_process`.
- Instrument group: `sf_note_on`, `sf_note_off`, `sf_all_notes_off`. (`sf_control` unused in v1.)
- Sampler group (optional layer): `sf_samples_loaded`. Meaningful only when samples are authored.
- Output group: `sf_output_channel_count` (→ 1), `sf_meter_base`.
- **No array group** (no step sequencer).

**Real-time rules (D2):** all allocation in `sf_init` (voices, reverb buffers, pitch tables); no
allocation / `memory.grow` / host calls / blocking inside `sf_process` or the note callbacks. The input
region is exposed but unused (host may write silence). Bounded work per block across 32 voices.

---

## 5. Bundle

Standard SatisFactory bundle structure. This plugin populates:

| File | Owner |
|---|---|
| `engine.wasm` | **engine build (this spec)** |
| `parameters.json` | **this deliverable** |
| `instrument/` (sample_map + FLAC) | editor — **only if** pop samples are added (optional) |
| `visualizer/` + `vis_config.json` | editor — bind the amp meter channel |
| `bus.json` | editor — name channel 0 (e.g. `amp`) |
| `phone_ui/`, `daw_ui/`, `control_map.json`, `presets/` | editor |

**DAW UI:** passive visualizer region only — the bubble field is a phone interaction, not a DAW control.

---

## 6. Staged build plan (each stage = a headless checkpoint)

1. **Synth core** — `note_on` → pitched one-shot; `decay`, `attack`, `level`.
   *Check:* `conformance.mjs` PASS, finite output, pitch tracks the note.
2. **Voice shaping** — `brightness`, `character`, and the `pop_depth`/`pop_time` blip.
   *Check:* spectral + pitch-envelope sanity.
3. **Dynamics** — `vel→gain` + `vel_sense → brightness`.
   *Check:* velocity sweep behaves.
4. **Sample layer** — `sf_samples_loaded`, pitched zones, `sample_mix` blend.
   *Check:* `engine_v2_tests` round-trip with a test zone.
5. **Reverb** — in-engine reverb, `reverb_mix` / `reverb_size`.
   *Check:* tail length vs size; RT-safe (no alloc in `sf_process`).
6. **Meter** — channel 0 = peak amplitude.
   *Check:* meter tracks output.

Validate each stage with `conformance.mjs` (generic ABI) and the VST3 `engine_v2_tests` harness before
moving on. No DAW needed until final audible confirmation.

---

## 7. Owned elsewhere (flagged, not in this spec)

- **Bubble-field element/subsystem** (spawn point, interval, drift, auto-pop) — SatisFactory +
  `sf_render` + phone app. New interactive element type.
- **Color→note palette editor window, spawn-rate slider, timeout setting** — phone-side. These drive
  phone behavior but send no MIDI, so they need a **"UI-local" control binding** (a control that doesn't
  emit to the shell). **Open SDK decision** to settle on the SatisFactory side.
- **XY pad** for `pop_depth` / `pop_time` — `phone_ui` layout element; the engine just exposes the two
  parameters.
