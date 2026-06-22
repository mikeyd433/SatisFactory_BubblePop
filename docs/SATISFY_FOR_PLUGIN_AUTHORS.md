# Building a Plugin — the `.satisfy` Project, Explained

A getting-started map of the **`.satisfy`** project file for someone authoring a new
SatisFactory instrument. It explains what's in the file, who owns each part, and what you
fill in. For the formal contract (decisions, versioning, edge cases) see
[`PROJECT_FILE_FORMAT.md`](PROJECT_FILE_FORMAT.md); for the *shipped* artifact see
[`schema/BUNDLE_SCHEMA_V2.md`](../schema/BUNDLE_SCHEMA_V2.md).

---

## 1. Two files, one instrument

You work with two different things, and it's worth keeping them straight from day one:

| | What it is | When you touch it |
|---|---|---|
| **`.satisfy`** (project) | The **editable working file**. Lossless — keeps everything, including authoring-only data. | The whole time you're designing. |
| **`synth_bundle/`** (bundle) | The **flattened, shippable** artifact. Lossy — repeaters expanded, audio transcoded, editor state dropped, then signed. | Once, at **Export Bundle**. |

The relationship is `.psd` → `.png`, or `.blend` → `.glb`: one you keep editing, one you
flatten for delivery. **You never hand-edit a bundle** — you re-export it from the project.
Because the project is a lossless superset, any bundle is fully reproducible from it.

---

## 2. On-disk shape: folder while editing, zip to share

- **While editing — a package folder.** On disk a `.satisfy` is a *directory* whose name ends
  in `.satisfy`. The editor treats it as one project but saves into the individual files inside,
  so auto-save only rewrites the file that changed (move an element → one small JSON rewrites,
  not your 200 MB of samples).
- **To share / archive — a single zipped file.** *Export Project* zips the folder into one
  portable `.satisfy`. Opening a zipped one unpacks it back to a working folder.
- **Assets are referenced by filename only**, never absolute paths — the project is
  self-contained and portable. A duplicate-named import is auto-renamed (`button_idle_1.png`),
  never silently overwritten.

---

## 3. The folder, part by part

```
my_synth.satisfy/                project_schema_version 2.0.0
├── project.json                 identity draft · engine provenance · editor state
├── engine/                      ← READ-ONLY to you (the "engine lane")
│   ├── engine.wasm              the DSP, imported as a pair
│   └── parameters.json          the knob list — the SAME file the bundle ships
├── control_map.json             param → MIDI CC/NRPN + pad → note
├── phone_ui/   { layout.json, assets/ }   the phone touch UI
├── daw_ui/     { layout.json, assets/ }   the desktop/VST UI
├── visualizer/ { *.glb, vis_config.json } 3D model + audio-reactive bindings
├── instrument/
│   ├── sample_map.json          zones → reference ORIGINALS in sources/
│   └── sources/  *.wav / *.flac your original audio, before transcoding
├── presets/    { presets.json } factory presets
├── bus.json                     live-data bus (meters / visuals)
├── physics.json                 RESERVED placeholder
└── repeaters.json               un-flattened repeater/component definitions
```

Two bundle files are **not** stored here because nothing authors them — they're produced at
export: `manifest.json` (from your `project.json` identity) and `signatures.json` (from signing).
A project is unsigned by nature; it's still in progress.

---

## 4. The write boundary — who owns what

There is exactly one rule, and it keeps the DSP and the UI from stepping on each other:

- **The engine lane owns `engine/` only** — `engine.wasm` + `parameters.json`. The editor treats
  this folder as **read-only**: it *binds to* the parameters (by id and index) but never writes
  them. `engine/parameters.json` is byte-identical between the project and the exported bundle.
- **The editor (you, in SatisFactory) owns everything else.**
- **Engine-import** is the one moment `engine/` is populated — you bring a built `engine.wasm`
  and its `parameters.json` in as a pair. The editor records where they came from in
  `project.json` provenance (including a hash of `parameters.json`, so it can warn you if the
  engine and your layouts have drifted out of sync) and never edits them again.

> Building the `engine.wasm` itself is a separate job — see
> [`ENGINE_AUTHORING_BRIEF.md`](ENGINE_AUTHORING_BRIEF.md). As a UI author you consume the
> parameter list it exposes; you don't write DSP here.

---

## 5. What you actually author

Everything outside `engine/`. The core loop is: **drop elements onto a workspace, bind them to
parameters, skin them, add sounds and presets.**

**Two workspaces, different element palettes.** `phone_ui` is the phone touch UI; `daw_ui` is the
desktop/VST UI. Each workspace gates which element types are allowed:

- **Phone UI:** `button`, `switch`, `xy_pad`, `swipe_zone`, `slider`, `indicator_light`, `pad`,
  `knob_filmstrip`, `meter`, `step_sequencer`, `bubble_field` *(phone-only)*.
- **DAW UI:** `button`, `switch`, `indicator_light`, `visualizer_region`, `knob_filmstrip`,
  `meter`, `step_sequencer`.

**Controls *are* elements.** There is no separate "control map" you hand-write — a control either
binds a parameter (slider → `cutoff`) or it doesn't (a `pad` plays a note; a `bubble_field` pops
notes from its own palette; a `meter` reads a bus channel). `control_map.json` is *derived* from
your elements at export (param → MIDI CC/NRPN, pad → note); in the project it additionally tracks
an `assigned_by: auto | user` flag so re-deriving defaults never stomps a binding you set by hand
(the flag is stripped at export).

**Sounds.** Import your original audio (any format) into `instrument/sources/`; zones in
`sample_map.json` reference those originals. You keep authoring cross-platform with no transcode;
the conversion to FLAC happens only at **Export Bundle**.

**The rest** — `visualizer/` (a `.glb` plus audio-reactive bindings in `vis_config.json`),
`presets/presets.json`, and the reserved `bus.json` / `physics.json` slots — round out the
instrument.

---

## 6. Authoring-only vs shipped (the lossless part)

The project keeps things the bundle throws away. That's the whole reason it exists:

| Authoring-only (project only) | Why the bundle drops it |
|---|---|
| `project.json` editor state + provenance | Bundle only needs the flattened `manifest.json`. |
| `instrument/sources/` originals | Bundle ships transcoded `samples/*.flac` instead. |
| `repeaters.json` definitions | Repeaters are *flattened* into concrete elements at export. |
| `control_map.json` `assigned_by` flags | Bundle's control map is the clean, schema-only form. |

At **Export Bundle** the transform is: emit `manifest.json` from identity, copy `engine/`
verbatim, strip the `assigned_by` flags, flatten repeaters → concrete elements + bindings,
transcode `sources/` → `samples/*.flac` and remap paths, copy the rest, then sign.

---

## 7. Day-one checklist for a new instrument

1. **New project** → a `my_synth.satisfy` folder is created with the skeleton above.
2. **Import the engine** — bring in `engine.wasm` + `parameters.json` as a pair (populates the
   read-only `engine/` lane and records provenance).
3. **Build the phone UI** — drop elements, bind controls to parameters, skin with your assets
   (dropped into `phone_ui/assets/`).
4. **Build the DAW UI** — the desktop layout (often a denser version of the same controls + a
   `visualizer_region`).
5. **Add sounds** — import originals into `instrument/sources/`, map zones in `sample_map.json`.
6. **Capture presets** — save parameter snapshots into `presets/presets.json`.
7. **Save as you go** — auto-save / Ctrl+S rewrite only the changed file in the folder.
8. **Export Bundle** — flatten + transcode + sign into `synth_bundle/`. Ship that.

---

## 8. Versioning

`project_schema_version: "2.0.0"` is stamped in `project.json`, co-versioned with the bundle
schema so the two move together; consumers reject majors they don't support. The mirrored
bundle-section files keep their own `schema_version` (`2.0.0`) exactly as in the bundle — the
project doesn't re-version them.

---

*See also: [`ARCHITECTURE_OVERVIEW.md`](ARCHITECTURE_OVERVIEW.md) (the whole-system map),
[`PROJECT_FILE_FORMAT.md`](PROJECT_FILE_FORMAT.md) (the formal `.satisfy` spec),
[`schema/BUNDLE_SCHEMA_V2.md`](../schema/BUNDLE_SCHEMA_V2.md) (the shipped bundle, incl. the
`bubble_field` element + its runtime reference model in §12).*
