# SatisFactory — Bundle Schema **v2.0.0** (DRAFT) — cartridge-era sections

**Status:** **DRAFT — pending ratification.** Defines the coherent schema bump for the cartridge era
(D12 + master spec). One **major** version (`schema_version: "2.0.0"`) covering all new sections at once,
so the format never has to migrate piecemeal. The cartridge-era runtime still **reads legacy `1.x`
effect bundles** (the saturator); new sampler cartridges stamp `2.0.0`.

Co-designed with **Engine ABI v2** (`SatisFactory_VST3/docs/ENGINE_ABI_V2.md`): the **sample-map**
below is the authoring form the host compiles into ABI v2's binary map; **bus channels** name ABI v2's
output indices.

> **In plain terms:** v1 bundles could describe a UI and a list of knobs. v2 adds everything a *played
> instrument* needs: the **sounds** and how they map to pads/keys, which **knob talks to which MIDI
> message**, saved **presets**, a reserved slot for **physics**, and the **channels** that carry live
> values (loudness, bands, sensors) to meters and visuals. Lists (zones, presets) are first-class;
> repeaters are a design-time convenience that stamp out concrete copies and disappear at export.

---

## 1. Decisions baked into this draft

| Decision | Choice |
|----------|--------|
| Version | **Major bump `2.0.0`**; runtime reads `1.x` (legacy effect) + `2.x` (cartridge). |
| Sample ownership | **Editor** imports → transcodes to **FLAC** → writes into the bundle (like image assets). |
| Array model | **Lists first-class where natural** (sample-map zones, presets); **repeaters flatten** to concrete elements at export; **`parameters` stays flat** (Claude's territory, unchanged). |
| Plugin identity | Instrument-first (ABI v2). |
| Control transport | USB-MIDI (D12) → the new **control-map** section. |

---

## 2. Bundle layout v2

```
synth_bundle/                       schema_version 2.0.0
├── manifest.json                   packaging: bundle_id, bundle_version  (+ engine ABI version)
├── engine.wasm                     engine build (ABI v2)                 ← packaging
├── parameters.json                 verbatim copy of project.json parameters
├── control_map.json                param→MIDI CC/NRPN + pad→note assignments     ← NEW (editor)
├── signatures.json                 D7 signed hash-manifest                ← signing
├── phone_ui/   { layout.json, assets/ }
├── daw_ui/     { layout.json, assets/ }
├── visualizer/ { *.glb, vis_config.json }
├── instrument/                                                           ← NEW (editor)
│   ├── sample_map.json             zones, layers, loops, RR, chokes + declared PCM bytes
│   └── samples/  *.flac            editor-transcoded, lossless
├── presets/                                                             ← NEW (editor)
│   └── presets.json                categories + factory snapshots (captured from running synth)
├── bus.json                        live-data bus channel definitions     ← NEW (editor)
└── physics.json                    RESERVED (versioned placeholder)       ← NEW (editor)
```

**Who writes what (write boundary, extended):**
- **Editor authors:** `phone_ui/`, `daw_ui/`, `visualizer/vis_config.json`, **`instrument/` (map + FLAC)**,
  **`control_map.json`**, **`presets/presets.json`**, **`bus.json`**, **`physics.json`**. Copies
  `parameters.json` verbatim.
- **Claude authors (separately, verbatim):** the `parameters` block only.
- **Packaging merges:** `engine.wasm`, `manifest.json`. **Signing:** `signatures.json`.

---

## 3. `instrument/sample_map.json` (NEW)

The generic sampler's content. Authoring form; the host flattens it to ABI v2's binary map (§4 there).

```json
{
  "schema_version": "2.0.0",
  "declared_pcm_bytes": 8388608,
  "zones": [
    {
      "id": "zone_000",
      "sample": "samples/cough_soft.flac",
      "root_note": 60,
      "key_low": 60, "key_high": 60,
      "vel_low": 1, "vel_high": 63,
      "loop_mode": "one_shot",
      "loop_start": null, "loop_end": null,
      "start_trim": 0,
      "gain": 1.0,
      "choke_group": 0,
      "rr_group": 0, "rr_index": 0
    }
  ]
}
```

| Field | Notes |
|-------|-------|
| `declared_pcm_bytes` | Total **decoded** PCM size; the host sizes the **D2-R2 static memory reservation** from this (ABI v2 follow-up #4). Editor computes it from source durations/format. |
| `zones[]` | **First-class list.** Each is one mapped sound region. |
| `root_note` / `key_low/high` | Pitch-mapped playback + the key range the zone covers. One-shot pads use `key_low==key_high==root_note`. |
| `vel_low/high` | Velocity layer this zone answers to (1–127). Multiple zones over the same keys, split by velocity = intensity layers (soft/normal/hard). |
| `loop_mode` | `one_shot` · `sustain` · `forward_back`. `loop_start/end` required unless `one_shot`. |
| `choke_group` | Non-zero zones in the same group cut each other off (hi-hat style). |
| `rr_group` / `rr_index` | Round-robin: zones sharing `rr_group` alternate by `rr_index`. |

**Editor side:** import audio → transcode to FLAC into `samples/` → audition (cheap per-sample now;
full playable preview later via the injection/hot-reload path) → author zones (hand or via the §7 array
drive).

---

## 4. `control_map.json` (NEW — from D12)

Maps parameters and pads to the USB-MIDI wire so the phone, the shell, and the DAW all agree.

```json
{
  "schema_version": "2.0.0",
  "continuous": [
    { "parameter": "filter_cutoff", "mode": "cc14",  "cc_msb": 1, "cc_lsb": 33 },
    { "parameter": "drive",         "mode": "cc7",   "cc": 12 },
    { "parameter": "macro_a",       "mode": "nrpn",  "nrpn": 1 }
  ],
  "pads": [
    { "element": "elem_021", "note": 60, "channel": 1 }
  ],
  "arrays": [
    { "parameter": "gate_seq", "length": 16, "index": 0, "transport": "sysex" }
  ]
}
```

| Field | Notes |
|-------|-------|
| `continuous[]` | One per **scalar** continuous parameter. `cc14` (MSB/LSB pair) is the **default for smooth controls**; `cc7` for coarse/discrete; `nrpn` when CC numbers run out. **Array params are excluded** — a single CC can't carry an N-step pattern. |
| `pads[]` | Maps a note-trigger element to a MIDI note. (The pad **element type** itself lands with P1; here we only fix the *binding*.) |
| `arrays[]` | One per **array parameter** (`type:"array"`, step sequencers). `index` is the engine array slot (Engine ABI v2 §4.1) and the SysEx array selector; `length` mirrors the param's `length`; `transport` is the wire (`sysex` — a MIDI SysEx bulk dump, `CARTRIDGE_ARCHITECTURE.md` §2.5). |

**Default assignment (editor, overridable):** continuous params get `cc14` pairs assigned in
`parameters` order, skipping reserved CCs (0/32 bank-select, 120–127 channel-mode); overflow → NRPN.
Pads get sequential notes from a base. The editor surfaces this and flags collisions. The shell
translates incoming CC/NRPN → **full-resolution normalized floats** into the engine param region, so
MIDI's coarseness never reaches the engine.

---

## 5. `presets/presets.json` (NEW)

Snapshots of a finished synth's parameter state. **Factory presets ship here; user presets live on the
phone.** Content is **captured from the running synth** (via preview/injection), not authored blind; the
editor authors the **categories** and places the **browser element**.

```json
{
  "schema_version": "2.0.0",
  "categories": ["Bass", "Lead", "FX"],
  "presets": [
    {
      "id": "preset_000", "name": "Wobble 1", "category": "Bass",
      "values": { "filter_cutoff": 0.42, "drive": 0.8 },
      "array_values": { "sequence": [0.0, 0.5, 1.0, 0.5] }
    }
  ]
}
```

`presets[]` and `array_values` are **first-class lists** (array params like the Nokia patterns snapshot
in full). Values are normalized `0..1`. The browser element + `categories` are editor-authored; the
`presets` array is populated by capture.

---

## 6. `bus.json` (NEW) — the live-data bus contract

Defines the named channels that carry live values into the UI: **engine outputs** (ABI v2 meter
indices), **phone sensors** (reserved), and **UI events**. Meters, audio-reactive skins, and the
visualizer bind to a channel **id**.

```json
{
  "schema_version": "2.0.0",
  "channels": [
    { "id": "amp",     "name": "Output Amplitude", "source": "engine_output", "index": 0, "range": [0.0, 1.0] },
    { "id": "band_lo", "name": "Low Band",         "source": "engine_output", "index": 1, "range": [0.0, 1.0] },
    { "id": "tilt_x",  "name": "Tilt X",           "source": "sensor", "sensor": "accel_x", "range": [-1.0, 1.0] },
    { "id": "kick",    "name": "Kick Event",       "source": "ui_event" }
  ]
}
```

| `source` | Meaning |
|----------|---------|
| `engine_output` | Reads ABI v2 `sf_meter_base[index]`. Powers meters, scopes, audio-reactive visuals (T3). |
| `sensor` | **Reserved, phone-only** (gyro/accel/camera). Static fallback on DAW. Surfaced when phone sensors are exposed. |
| `ui_event` | A UI/physics-emitted event channel. |

**Extends existing bindings:** a `vis_config` binding (and, later, a reactive skin) may target a bus
**`channel`** in addition to a `parameter` — that is the audio-reactive (engine-output) path the current
v1 `parameter`-only bindings can't express.

---

## 7. `physics.json` (NEW — RESERVED)

A versioned placeholder so the slot exists from day one (the spec wants physics reserved now, built
later). Empty but stamped; the runtime tolerates it.

```json
{ "schema_version": "2.0.0", "objects": [], "solvers": [], "reserved": true }
```

When physics lands (Phase 4 of the master spec, rigid-body solver first), `objects`/`solvers` fill in
and emitter outputs route through `bus.json` `ui_event` channels into the engine's note input (ABI v2).

---

## 8. Array / indexed model (the chosen "lists where natural")

- **First-class lists:** `sample_map.zones`, `presets.presets`, preset `array_values`. These are
  genuinely indexed and the schema represents them directly.
- **Repeaters flatten:** the editor's repeater/component (P3) is **authoring-only**. Stamping "20
  mouths" or "16 steps" emits **concrete** layout elements + concrete bindings at export; the runtime
  sees no arrays of elements. Auto-binding rides the lists — `pad[i]` → `zone[i]` / `note[i]` is resolved
  at stamp time, then flattened.
- **`parameters` stays flat** — unchanged from v1, Claude's verbatim territory. (No indexed param slots;
  the rejected "first-class arrays everywhere" option would have added them.)
- **§7 data-table drive (P3 Wave 2):** fill rows (name, sample, root note) → the zone list configures
  itself. Rides the first-class zone list; no schema change needed.

---

## 9. Versioning & taxonomy

- **`schema_version: "2.0.0"`** stamped in **every** bundle JSON (layout ×2, vis_config, parameters,
  sample_map, control_map, presets, bus, physics, signatures). Consumers reject majors they don't
  support; the cartridge runtime supports `1` (legacy effect) and `2`.
- **D8 taxonomy update:** `schema_version` (these formats) bumps to 2.0.0. **`protocol_version`** is
  **redefined for the USB-MIDI + injection era** (the OSC wire it described is retired by D12) — settle
  the exact value with the runtime. **`bundle_version`** (publisher content) unchanged in meaning.
- **`engine.wasm` ABI version** (2) is reported by the engine at runtime (`sf_abi_version`) and may also
  be recorded in `manifest.json` for pre-flight checks.

---

## 10. Machine schemas (status) + what's still deferred

**Written & validated this pass** (in `schema/`, checked by `validate_v2.mjs` — 6 fixtures + 6 negative
cases, all green):
- `sample_map.schema.json`, `control_map.schema.json`, `presets.schema.json`, `bus.schema.json`,
  `physics.schema.json` — the five new sections, each with an `examples/` fixture.
- `vis_config.v2.schema.json` — extends the v1 binding so a binding may target a **bus channel** (the
  audio-reactive path) as well as a parameter; exactly one of `parameter`/`channel` is set.

**Still deferred to the build phases:**
- **`layout.json` v2** — version bump `1.0.0 → 2.0.0` plus the **new control types + skinning**
  (knob/filmstrip, pad element, meter, scope, keyboard, dropdown, readout; rotation / layered skins /
  alpha-mask hit areas). These are **P1/Cat-1 additions**; the version bump must be coordinated with the
  **editor's emit** (`layout_serializer` currently writes `"1.0.0"`) and the **VST3/preview parsers**
  (accept `1.x` legacy + `2.x`). Not done here to avoid desyncing the locked v1 contract from live code.
- ~~Exact **binary sample-map byte layout**~~ — **FINALIZED** (VST3 repo `docs/ENGINE_ABI_V2.md` §4):
  16 B header + 48 B little-endian zone records, now executed end-to-end by the reference v2 sampler +
  host (`WasmEngine::loadSamples`) + `engine_v2_tests`. The authoring form here (§3) and the compiled
  form are 1:1.
- The locked **v1** `layout.schema.json` / `vis_config.schema.json` are **left untouched**; their v2
  successors live alongside (this is why `vis_config.v2.schema.json` is a separate file).
- **`bubble_field` element (DONE in `layout.v2.schema.json`)** — a phone-only particle/emitter field
  (§12). Added to the v2 element enum + `oneOf` + `$defs` (`paletteEntry`/`bubbleEmitter`/
  `bubbleFieldConfig`); the editor authors + serializes it and `sf_render` ships the reference
  simulation. **Additive** — the v2 schema is a superset, so existing layouts are unaffected.

---

## 11. Ratification

The new-section machine schemas + fixtures are **written and validated** (§10). Remaining on approval:
the **`layout.json` v2** bump (coordinated with the editor emit + the VST3/preview parsers) and folding
`LAYOUT_SCHEMA.md` references to 2.0.0. The write-boundary memory + D12 already reflect the editor's
expanded ownership.

---

## 12. `bubble_field` element (layout v2, phone-only)

A self-animating field of bubbles. Bubbles spawn from one or more **emitters**, drift around, and
play a note when **tapped (popped)**. The element binds **no parameter**: a pop emits
`note_on(palette[color], sizeToVel(size))` where the note comes from the popped bubble's color via
its emitter's palette. Everything else — spawning, drift, timeout — is phone-local config. The
runtime (phone app) simulates the field; SatisFactory only authors and exports the config and draws
an animated reference render (`sf_render`'s `BubbleFieldView`) / a static placeholder when empty.

`bubble_field` is **phone-only** (in the `phone_ui` element enum, not `daw_ui`).

> **Silence rule:** only a **tap** emits a note. A bubble that times out (`lifetime`) or drifts
> off-screen despawns **silently** — it sends nothing to the engine.

```json
{
  "id": "elem_008",
  "type": "bubble_field",
  "name": "Bubbles",
  "x": 0.0, "y": 0.0, "width": 1.0, "height": 0.85,
  "layer": 0,
  "bubble_asset": "bubble.png",
  "field": {
    "max_bubbles": 24,
    "seed": 0,
    "emitters": [
      {
        "source": "point", "edge": "bottom", "x": 0.2, "y": 0.95,
        "spawn_rate": 2.0, "spawn_timing": "poisson",
        "motion": "buoyancy", "drift_speed": 0.08, "wobble": 0.3,
        "edge_behavior": "despawn",
        "size_min": 0.04, "size_max": 0.10,
        "velocity_curve": "linear", "velocity_min": 1, "velocity_max": 127,
        "lifetime": 6.0,
        "palette": [
          { "color": "#FF5555", "note": 60, "weight": 1.0, "asset": "bubble_red.png" },
          { "color": "#55FF55", "note": 64, "weight": 1.0, "asset": null }
        ]
      }
    ]
  }
}
```

| Field | Type | Notes |
|-------|------|-------|
| `bubble_asset` | string \| null | Optional bubble sprite PNG (in `phone_ui/assets/`); `null` = runtime-drawn bubble. |
| `field` | object | The field config (below). |

**`field`** (field-level + emitter list):

| Field | Type | Notes |
|-------|------|-------|
| `max_bubbles` | integer ≥ 1 | Screen-wide cap on concurrent live bubbles, **shared across all emitters**. Independent of the engine's 32-voice limit. |
| `seed` | integer ≥ 0 | `0` = nondeterministic (time-seeded); non-zero = reproducible field (for presets/demos). |
| `emitters` | array (≥ 1) | One or more **independent** emitters (below). |

**`emitters[]`** — each emitter is fully self-contained (its own rate, motion, size→velocity,
lifetime, and palette):

| Field | Type | Notes |
|-------|------|-------|
| `source` | enum | `"point"` (uses `x`/`y`) or `"edge"` (uses `edge`). |
| `edge` | enum | `"bottom"`/`"top"`/`"left"`/`"right"`. Carried even when `source` is `point` (D8: never omit). |
| `x`, `y` | number 0.0–1.0 | Spawn anchor as a fraction of the element box (used when `source` is `point`). |
| `spawn_rate` | number ≥ 0 | Bubbles per second. |
| `spawn_timing` | enum | `"poisson"` (organic) or `"fixed"` (evenly spaced). |
| `motion` | enum | `"buoyancy"` (directional rise) or `"wander"` (omnidirectional). |
| `drift_speed` | number | Box fractions per second. |
| `wobble` | number 0.0–1.0 | Per-bubble path wobble. |
| `edge_behavior` | enum | `"wrap"`, `"bounce"`, or `"despawn"` (drift off = silent timeout). |
| `size_min`, `size_max` | number 0.0–1.0 | Bubble radius range as a fraction of the box's shorter side. |
| `velocity_curve` | enum | `"linear"` or `"eased"` — shape of size → MIDI velocity. |
| `velocity_min`, `velocity_max` | integer 1–127 | Velocity range the size maps into. |
| `lifetime` | number ≥ 0 | Seconds before an un-popped bubble times out (silently). |
| `palette` | array | Color→note entries (below). |

**`palette[]`** — each entry is one color option (color→note) plus an optional custom graphic:

| Field | Type | Notes |
|-------|------|-------|
| `color` | string | `#RRGGBB` hex. **Phone-local** — the engine never sees color; selection is mediated by the `note`. Editor swatch + runtime **tint/fallback**. |
| `note` | integer 0–127 | MIDI note a pop of this color plays. |
| `weight` | number ≥ 0 | Relative at-spawn draw weight (equal weights = uniform). |
| `asset` | string \| null | Optional **per-color bubble PNG** (in `phone_ui/assets/`) so each color can have its own designed graphic. Render precedence: this `asset` → the element's `bubble_asset` → a tinted circle. |

> **Distinct-note constraint:** two colors mapping to the **same note** are indistinguishable to the
> engine (and can't select different samples). Per-color sounds require **distinct notes per color**.

### Bubble field — runtime behavior (reference model)

The fields above describe *intent*; this section pins the **exact dynamics** so every runtime (phone
app, editor/preview simulation) behaves identically. All positions are in **normalized box space**
`[0,1]×[0,1]`, origin top-left, y-down (the element's own box). A bubble's `radius` is a fraction of
the box's **shorter side**. Time `t`/`dt` is in seconds. Reference constants:

```
WOBBLE_AMP  = 0.15   // max lateral speed (box fractions/s) at wobble = 1
WOBBLE_FREQ = 0.7    // Hz
MAX_DT      = 0.05   // clamp dt per step (frame-rate independence + stability)
```

**Determinism (PRNG).** All randomness uses **mulberry32**, a 32-bit PRNG, so a seeded field
reproduces bit-for-bit across implementations:

```
mulberry32(state):                       // state is uint32
  state = (state + 0x6D2B79F5) mod 2^32
  t = state
  t = (t XOR (t >>> 15)) * (t OR 1)              mod 2^32
  t = ((t + ((t XOR (t >>> 7)) * (t OR 61))) mod 2^32) XOR t
  return ((t XOR (t >>> 14)) mod 2^32) / 2^32    // in [0,1)
```

`field.seed == 0` → seed from a runtime clock (nondeterministic). Otherwise each emitter `i` gets its
own stream seeded `mix(seed, i)` with `mix(a,b) = (a*0x9E3779B1 + b*0x85EBCA77 + 0x165667B1) mod 2^32`,
so emitters are independent and reproducible.

**Spawn scheduling (per emitter).** Keep a countdown `timeToNext`; each step subtract `dt`, and while
`timeToNext ≤ 0` spawn one bubble (if `liveCount < max_bubbles`, else skip) and add the next interval:
- `fixed`: `interval = 1 / spawn_rate`
- `poisson`: `interval = -ln(max(u, 1e-9)) / spawn_rate`, `u = mulberry32()`
- `spawn_rate ≤ 0` → never spawn.

**At spawn** (draw from the emitter stream, in this order):
1. **position** — `point`: `(x, y)`. `edge` with `s = u`: bottom `(s,1)`, top `(s,0)`, left `(0,s)`, right `(1,s)`.
2. **radius** — `r = size_min + u·(size_max − size_min)` (swap if `size_min > size_max`).
3. **color/note/graphic** — weighted pick over `palette` by `weight` (`target = u·Σweight`); the chosen entry fixes the bubble's `note`, its tint `color`, and its `asset` (per-color graphic, if any). Empty palette → no note (the bubble floats but a pop is silent).
4. **wobble phase** — `φ = u·2π`.
5. **base direction** `d` (unit):
   - `buoyancy` → inward normal of the spawn edge: bottom `(0,−1)`, top `(0,1)`, left `(1,0)`, right `(−1,0)`; a `point` source rises `(0,−1)`.
   - `wander` → `θ = u·2π`, `d = (cosθ, sinθ)`.
6. **velocity** (MIDI) — from `r` via the curve (below).

**Per-step integration** (each live bubble):
```
age += dt
vLat = wobble · WOBBLE_AMP · sin(2π·WOBBLE_FREQ·age + φ)   // lateral speed
perp = (−d.y, d.x)                                         // d rotated +90°
v    = d · drift_speed + perp · vLat
pos += v · dt
```
Then apply `edge_behavior` with margin `r`:
- **wrap** — if `pos.x < −r` add `1+2r`; if `pos.x > 1+r` subtract `1+2r` (same for y).
- **bounce** — if `pos.x < r`: `pos.x = r`, `d.x = −d.x`; if `pos.x > 1−r`: `pos.x = 1−r`, `d.x = −d.x` (same for y). Elastic (no damping).
- **despawn** — remove when the center leaves `[−r, 1+r]` on either axis (silent).

**Timeout.** When `age ≥ lifetime`, remove the bubble **silently** (no note). `max_bubbles` caps the
total live count across all emitters.

**size → velocity.**
```
t = clamp((r − size_min) / (size_max − size_min), 0, 1)   // t = 1 if size_max == size_min
c = (velocity_curve == "eased") ? t·t·(3 − 2t) : t        // smoothstep vs linear
velocity = clamp(round(velocity_min + (velocity_max − velocity_min)·c), 1, 127)
```

**Pop (tap).** Hit-test the **topmost** (most-recently-spawned) bubble whose circle contains the
touch; emit `note_on(note, velocity)` immediately followed by `note_off(note)`, then remove it. A tap
on empty space, or on a bubble whose emitter had an empty palette, plays nothing.

> SatisFactory ships this exact model in `sf_render` (`BubbleFieldSim`), so the editor/preview
> animation is the reference implementation the phone app/VST must match.
