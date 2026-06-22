# `BubblePop.satisfy` — the editor project package

This repo ships **`BubblePop.satisfy/`**, the editable SatisFactory project assembled from the
engine deliverable. It's a `.satisfy` *package folder* (per
[`SATISFY_FOR_PLUGIN_AUTHORS.md`](SATISFY_FOR_PLUGIN_AUTHORS.md)) — drop the folder into the
SatisFactory editor to open it. *Export Project* zips it for sharing; *Export Bundle* flattens it
into a shippable `synth_bundle/`.

Every authored file is **validated against the SDK's v2 schemas** (vendored under
[`../schema/`](../schema) and [`../docs/sdk/`](sdk)) — see **Conformance** below.

## What's in it

```
BubblePop.satisfy/             project_schema_version 2.0.0
├── project.json               identity (bundle_id/version) · engine_provenance (parameters_sha256) · editor_state
├── engine/                    ← engine lane (read-only to the editor)
│   ├── engine.wasm            DSP, ABI v2 — built from ../../engine/engine.c
│   └── parameters.json        the 12-param contract (byte-identical to the deliverable)
├── control_map.json           PROJECT form: params[id,cc,channel,assigned_by] + pads (bundle form derived at export)
├── phone_ui/   layout.json    bubble_field + XY pad (pop_time/pop_depth) + 8 knobs + level slider + natural switch + amp meter
│   └── assets/                skin images (filename-referenced; empty → editor defaults)
├── daw_ui/     layout.json    visualizer_region + 11 knobs + natural_pitch switch + amp meter
│   └── assets/
├── visualizer/ vis_config.json  region "daw_visualizer": shape_key "pulse" ← bus channel "amp"
│   └── bubble.glb             procedural bubble (glTF 2.0) with a "pulse" morph target
├── instrument/ sample_map.json        DEFAULT: one SinglePop zone (all keys) → sources/SinglePop.wav
│   ├── sample_map.percolor.json       per-colour variant (add TriplePop/BigPop to enable)
│   └── sources/SinglePop.wav  procedural pop, committed; drop TriplePop/BigPop here for per-colour
├── presets/    presets.json   6 factory presets (categories + full 12-param snapshots)
├── bus.json                   names engine meter channel 0 → "amp" (source: engine_output)
├── physics.json               RESERVED placeholder (objects/solvers empty, reserved:true)
└── repeaters.json             empty (BubblePop authors concrete elements directly)
```

`manifest.json` and `signatures.json` are **not** here by design — they're produced at *Export
Bundle*, not authored. A project is unsigned by nature.

## Conformance (verified)

```sh
python3 schema/validate_bubblepop.py     # no npm / no network needed
```

This dependency-free checker self-tests its JSON-Schema engine against the SDK's official example
fixtures (must pass) + negative cases (must fail), then validates every BubblePop file. All green:

- **8 schema-backed files** validate against the bundle schemas in `schema/`: both layouts
  (`layout.v2`), `vis_config` (`vis_config.v2`), `sample_map` (×2), `presets`, `bus`, `physics`.
- **`control_map.json`** is checked in its **project authoring form** (`params`/`pads` +
  `assigned_by`), which intentionally differs from the bundle schema; the **derived** bundle form
  (the §7 export transform) is *also* verified against `control_map.schema.json`.
- **`project.json` / `repeaters.json` / `parameters.json`** (no JSON schema) match their prose
  specs in `docs/sdk/PROJECT_FILE_FORMAT.md` §5 field-by-field.
- **Cross-references**: all 12 params bound in both workspaces + in `control_map`; the `vis_config`
  region id matches the DAW `visualizer_region` element and its model file; every meter and the
  visualizer binding reference a real `bus.json` channel; `parameters_sha256` matches on disk.

The reconciliation reference is `docs/sdk/SCHEMA_RECONCILIATION.md`.

## Project ↔ bundle deltas (intentional, applied at Export Bundle)

- `instrument/sample_map.json` zones reference `sources/*.wav`; export transcodes to
  `samples/*.flac` and remaps the paths (zone data + `declared_pcm_bytes` otherwise unchanged).
- `control_map.json` carries `assigned_by` and the authoring `params/pads` shape; export strips the
  flags and emits the schema's `continuous/pads/arrays` (derived from `parameters`).
- `repeaters.json` is project-only (flattened/dropped at export); `project.json` `identity` →
  `manifest.json`; `engine_provenance` + `editor_state` dropped.

## How the parts line up with the engine

- **12 parameters**, engine order, bound across both workspaces: `pop_time`/`pop_depth` are the
  phone XY-pad axes (X = time snappy→slow, Y = depth small→big, via the inverted `[1,0]` range) and
  plain knobs in the DAW; `natural_pitch` is a toggle switch; the rest are knobs/slider.
- **1 meter channel** (engine `sf_meter_base`, channel 0 = per-block output peak) is named `amp`
  in `bus.json` (`source: engine_output`, `index: 0`) and drives the visualizer + the UI meters.
- **Colour→note palette** lives in the phone `bubble_field` emitter (`field.emitters[].palette`,
  each entry `{color, note, weight, asset}`; UI-local — the engine never sees colour). Notes
  57/62/67 align with the per-colour sample zones.
- **Sample layer is optional, off by default** (`sample_mix = 0`); the synth voice plays for every
  colour with or without audio.

## Rebuilding `engine/engine.wasm`

The committed wasm was built with clang 18 (freestanding, MVP feature set — no bulk-memory
dependency, for the widest host compatibility):

```sh
# tiny freestanding libc intrinsics, because clang -O2 lowers the sf_init clear-loops to memset:
printf 'typedef __SIZE_TYPE__ size_t;\n\
void*memset(void*d,int c,size_t n){unsigned char*p=d;for(size_t i=0;i<n;++i)p[i]=(unsigned char)c;return d;}\n\
void*memcpy(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;for(size_t i=0;i<n;++i)a[i]=b[i];return d;}\n\
void*memmove(void*d,const void*s,size_t n){unsigned char*a=d;const unsigned char*b=s;if(a<b)for(size_t i=0;i<n;++i)a[i]=b[i];else for(size_t i=n;i>0;--i)a[i-1]=b[i-1];return d;}\n\
int memcmp(const void*x,const void*y,size_t n){const unsigned char*a=x,*b=y;for(size_t i=0;i<n;++i)if(a[i]!=b[i])return (int)a[i]-(int)b[i];return 0;}\n' > /tmp/wasm_builtins.c

clang --target=wasm32 -nostdlib -O2 -Wl,--no-entry -Wl,--export-memory \
  -o BubblePop.satisfy/engine/engine.wasm engine/engine.c /tmp/wasm_builtins.c
```

The canonical engine source + Windows build script live at the repo root (`engine/`,
`build_engine.ps1`). After any re-import, update `engine_provenance.parameters_sha256` in
`project.json` so the editor can warn on drift.

## Status of the placeholders

- **Pop audio** — `sources/SinglePop.wav` is generated and committed; it's the **default** pop
  (every bubble plays it, pitched to its note). Optional: add `TriplePop.wav` + `BigPop.wav` and
  switch the project to `sample_map.percolor.json` for per-colour pops.
- **UI skins** — intentionally left to the editor's built-in defaults; `phone_ui/assets/` and
  `daw_ui/assets/` stay empty until you import art (every element's `asset` fields are `null`).
- **`visualizer/bubble.glb`** — a **working** placeholder: it carries a `pulse` shape key that the
  `vis_config` binding drives from the `amp` channel, so the visualizer reacts out of the box.
  **Final art is to be supplied** — `vis_config.v2` has no field for a status note (the schema is
  closed), so this is the note: when you drop in the final model, keep the morph-target name
  `pulse` (and node `Bubble` / material `BubbleSkin`) or update `vis_config.json` to match.
```
