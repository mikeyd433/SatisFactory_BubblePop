# `BubblePop.satisfy` — the editor project package

This repo now ships **`BubblePop.satisfy/`**, the editable SatisFactory project assembled from
the engine deliverable. It's a `.satisfy` *package folder* (per
[`SATISFY_FOR_PLUGIN_AUTHORS.md`](SATISFY_FOR_PLUGIN_AUTHORS.md)) — drop the folder into the
SatisFactory editor to open it. *Export Project* zips it for sharing; *Export Bundle* flattens
it into a shippable `synth_bundle/`.

## What's in it

```
BubblePop.satisfy/             project_schema_version 2.0.0
├── project.json               identity · engine provenance (sha256 + drift guard) · editor state
├── engine/                    ← engine lane (read-only to the editor)
│   ├── engine.wasm            DSP, ABI v2 — built from ../../engine/engine.c
│   └── parameters.json        the 12-param contract (byte-identical to the deliverable)
├── control_map.json           param→CC (CC 20–31) + bubble palette colour→note; assigned_by: auto
├── phone_ui/   layout.json    bubble_field + XY pad (pop_time/pop_depth) + knobs/slider/switch/meter
│   └── assets/                skin images (filename-referenced)
├── daw_ui/     layout.json    visualizer_region + 11 knobs + natural_pitch switch + meter
│   └── assets/
├── visualizer/ vis_config.json  amp-reactive bindings (scale/emissive) → bubble.glb
│   └── bubble.glb             procedural low-poly bubble (valid glTF 2.0)
├── instrument/ sample_map.json        DEFAULT: one SinglePop zone (all keys) → sources/SinglePop.wav
│   ├── sample_map.percolor.json       per-colour variant (add TriplePop/BigPop to enable)
│   └── sources/SinglePop.wav  procedural pop, committed; drop TriplePop/BigPop here for per-colour
├── presets/    presets.json   6 factory presets (full 12-param snapshots)
├── bus.json                   names engine meter channel 0 → "amp"
├── physics.json               RESERVED placeholder
└── repeaters.json             empty (BubblePop authors concrete elements directly)
```

`manifest.json` and `signatures.json` are **not** here by design — they're produced at *Export
Bundle*, not authored. A project is unsigned by nature.

## How the parts line up with the engine

- **12 parameters**, engine order, bound across both workspaces: `pop_time`/`pop_depth` are the
  phone XY-pad axes (X = time snappy→slow, Y = depth small→big) and plain knobs in the DAW;
  `natural_pitch` is a toggle switch; the rest are knobs/slider.
- **1 meter channel** (engine `sf_meter_base`, channel 0 = per-block output peak) is named `amp`
  in `bus.json` and drives the visualizer (bubble scale + emissive) and the UI meters.
- **Colour→note palette** lives in the phone `bubble_field` (UI-local: it sends `note_on`
  directly; the engine never sees colour). Notes 57/62/67 align with the per-colour sample zones.
- **Sample layer is optional and off by default** (`sample_mix = 0`). The synth voice plays for
  every colour with or without audio present.

## Rebuilding `engine/engine.wasm`

The committed wasm was built in this environment with clang 18 (freestanding, MVP feature set —
no bulk-memory dependency, for the widest host compatibility):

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
`build_engine.ps1`). After any re-import, update `wasm.sha256` / `parameters.sha256` in
`project.json` (the `drift_guard` block) so the editor can warn on drift.

## Status of the placeholders

- **Pop audio** — `sources/SinglePop.wav` is generated and committed; it's the **default** pop
  (every bubble plays it, pitched to its note). Optional: add `TriplePop.wav` + `BigPop.wav` and
  switch the project to `sample_map.percolor.json` for per-colour pops.
- **UI skins** — intentionally left to the editor's built-in defaults; `phone_ui/assets/` and
  `daw_ui/assets/` stay empty until you import art.
- **`visualizer/bubble.glb`** — a working procedural placeholder; **final art to be supplied**
  (`vis_config.json` flags `model_status: placeholder_pending_final_art`). Keep node `Bubble` /
  material `BubbleSkin`, or update `vis_config.json` to match the final model.
