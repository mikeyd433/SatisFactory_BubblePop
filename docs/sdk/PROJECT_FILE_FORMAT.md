# SatisFactory — Project File Format (`.satisfy`)

**The editable working file.** This is the file SatisFactory reads and writes while you design a
synth. It is **not** the thing you ship — that is the exported `synth_bundle/`. Same relationship as a
Photoshop `.psd` to an exported `.png`, or a Blender `.blend` to a `.glb`: one you keep editing, one
that gets flattened for delivery.

**Status:** DRAFT — pending confirmation of the items in §10. Co-versioned with Bundle Schema v2.0.0.

---

## 0. Plain terms

The exported bundle is **lossy** — exporting throws information away (it flattens repeaters into
concrete copies, transcodes your original audio to FLAC, and drops editor state). Once you only have a
bundle, you can't get back to how you were authoring. The project file is the **lossless superset**: it
carries *everything the bundle has* **plus** the authoring-only data the bundle discards, so any export
is fully reproducible from it and you never lose authoring intent.

---

## 1. Decisions baked into this draft

| Decision | Choice | Why |
|----------|--------|-----|
| **On-disk shape** | **Hybrid** — a *package folder* while editing; zips to a single `.satisfy` file to share | Auto-save only rewrites the one file that changed (move an element → rewrite one small JSON, not 200 MB of samples). Sharing stays "one file." |
| **Internal layout** | **Mirror the bundle** — same file split as the export, plus authoring-only files | Export becomes almost a no-op: flatten repeaters, transcode audio, copy the rest, sign. `parameters.json` is the *literal same file* in project and bundle. |
| **Lossless scope** | `engine.wasm` + `parameters.json` ride *inside* the project, read-only | The project stays self-contained and reproducible without reaching out to other folders. |
| **Write boundary** | Editor owns everything **except** `engine/` | Makes the existing rule literal: Claude Code (the engine lane) owns `engine/`; SatisFactory owns the rest. |

---

## 2. On-disk shape (hybrid)

- **While editing — a package folder.** On disk, a `.satisfy` is a *directory*. SatisFactory treats
  it as a single project but saves into individual files inside it. Auto-save rewrites only the file(s)
  that changed, so continuous saving stays fast even with large sample sets (P2).
- **To share / archive — a single zipped file.** "Export Project" (distinct from "Export Bundle") zips
  the folder into one portable `.satisfy` file. Opening a zipped one unpacks it back into a working
  folder.
- Both the folder and the zip use the **`.satisfy`** extension (standard package-bundle pattern).
- All assets are referenced **by filename only**, never absolute paths — self-contained and portable
  (unchanged from the original spec). Duplicate-filename imports auto-rename the newer file
  (`button_idle_1.png`); never overwrite silently (unchanged).

---

## 3. Internal layout (mirror the bundle)

`NEW` marks authoring-only items that exist **only** in the project file (never in the bundle).
`engine-lane` marks the read-only region Claude Code owns.

```
project.satisfy/                  project_schema_version 2.0.0   (folder, or zipped to one file)
├── project.json                       NEW · editor — project identity draft, editor state, provenance
├── engine/                            engine-lane (read-only to the editor)
│   ├── engine.wasm                    the DSP, copied in at engine-import
│   └── parameters.json                the knob list, verbatim — the SAME file the bundle ships
├── control_map.json                   editor — param→MIDI + pad→note  (+ NEW auto/override flags)
├── phone_ui/   { layout.json, assets/ }   editor — layout.json may still contain repeaters
├── daw_ui/     { layout.json, assets/ }   editor
├── visualizer/ { *.glb, vis_config.json }  editor
├── instrument/                        editor
│   ├── sample_map.json                zones — references ORIGINALS in sources/ (not FLAC yet)
│   └── sources/  *.wav / *.flac / …   NEW · original imported audio, before transcoding
├── presets/    { presets.json }       editor
├── bus.json                           editor
├── physics.json                       editor (RESERVED placeholder)
└── repeaters.json                     NEW · editor — repeater/component definitions, un-flattened
```

**"Mirror" has two deliberate exceptions** — the bundle's two *generated* files are **not** stored in
the project, because nothing authors them; they are produced at export:

- `manifest.json` — emitted at export from `project.json`'s identity fields (packaging step).
- `signatures.json` — generated fresh at the signing step. A project file is unsigned by nature (it's
  in progress), so storing a signature would be meaningless.

---

## 4. The write boundary, made literal

The original rule ("Claude Code writes `parameters`; SatisFactory writes `layouts`") predates the
cartridge-era bundle, which now has ~10 sections. The clean restatement:

- **Engine lane (Claude Code) owns `engine/` only** — `engine.wasm` + `parameters.json`. The editor
  treats this folder as read-only and never modifies it. The editor *binds to* `parameters.json` (by id
  and index) but does not write it.
- **Editor (SatisFactory) owns everything else** in the project folder.
- **Engine-import** is the one moment `engine/` is populated: you bring a built `engine.wasm` + its
  `parameters.json` into the project as a pair. The editor records where they came from in
  `project.json` provenance (§5) and never edits them afterward.

---

## 5. Authoring-only sections (the reason the project file exists)

### `project.json` — project + editor metadata (NEW)
Not to be confused with the *old* conflated `project.json`. This one holds **only** project-level
metadata, never the bundle data (that lives in the mirrored files above).

```json
{
  "project_schema_version": "2.0.0",
  "identity": { "bundle_id": "com.satisfaction.bubblepop", "bundle_version": "0.3.0" },
  "engine_provenance": {
    "source": "engine_dev (Claude Code)", "abi_version": 2,
    "parameters_sha256": "…", "imported_at": "2026-06-21T10:00:00Z"
  },
  "editor_state": {
    "active_workspace": "phone",
    "viewport_preview": "phone_portrait",
    "theme": "dark",
    "last_selection": "elem_001"
  }
}
```

- `identity` is the draft of what becomes `manifest.json` at export.
- `engine_provenance` records the engine-import (§4) — including a hash of `parameters.json` so the
  editor can warn if the engine and the layouts have drifted out of sync.
- `editor_state` restores your working context between sessions. **Undo/redo history is session-only —
  not persisted** (proposed; see §10).

### `repeaters.json` — un-flattened repeaters/components (NEW · P3)
The repeater system stamps out concrete elements at export ("20 mouths," "16 steps") and the runtime
sees no arrays of elements. The *definition* of that repeater can only live here — without it you could
never edit "20 mouths" as one repeater again. Holds the template, the count, and the array-indexed
auto-binding rule (`pad[i] → zone[i]`). At export, this is resolved into concrete layout elements +
concrete bindings, then dropped.

### `instrument/sources/` — original audio (NEW)
The bundle stores transcoded FLAC; the project keeps your **originals** (any format). `sample_map.json`
in the project references files in `sources/`. At export, originals are transcoded to FLAC into
`samples/`, and the sample-map's paths are remapped accordingly (the zone data — root note, key/vel
ranges, loops, `declared_pcm_bytes` — is unchanged).

### `control_map.json` — auto/override tracking (NEW fields)
The bundle's `control_map.json` is the clean form from the schema. The project's copy adds a per-entry
`"assigned_by": "auto" | "user"` flag. This lets the editor re-derive default CC assignments without
stomping any binding you set by hand. The flag is **stripped at export** (the bundle stays schema-clean).

---

## 6. What is *not* in the project file

| Not stored | Where it comes from |
|------------|---------------------|
| `manifest.json` | Generated at export from `project.json` → `identity`. |
| `signatures.json` | Generated at the signing step. Projects are unsigned by nature. |
| `samples/*.flac` | Produced at export by transcoding `instrument/sources/`. |
| Undo/redo history | Session-only (proposed). |

---

## 7. Export: project → bundle (the losslessness proof)

Every bundle file is derivable from the project, and every authoring-only item is retained. That is what
"lossless" means here.

| Project | → Bundle | Transform at export |
|---------|----------|---------------------|
| `project.json` `identity` | `manifest.json` | Emit identity fields; drop editor state + provenance. |
| `engine/engine.wasm` | `engine.wasm` | Copy. |
| `engine/parameters.json` | `parameters.json` | Copy **verbatim** (same file). |
| `control_map.json` | `control_map.json` | Strip `assigned_by` flags. |
| `phone_ui/`, `daw_ui/` + `repeaters.json` | `phone_ui/`, `daw_ui/` | **Flatten** repeaters → concrete elements + bindings; drop `repeaters.json`. |
| `instrument/sources/*` + `sample_map.json` | `instrument/samples/*.flac` + `sample_map.json` | **Transcode** originals → FLAC; remap sample paths. |
| `visualizer/`, `presets/`, `bus.json`, `physics.json` | same | Copy. |
| — | `signatures.json` | Generated by signing. |

---

## 8. Save & auto-save behavior (hybrid)

- **Auto-save:** continuous, in place, into the package folder — **only the changed file is rewritten**
  (the win of the package-folder shape with large sample sets).
- **Ctrl+S:** explicit save (same effect, on demand).
- **Export Project (zip):** writes a single portable `.satisfy` file from the folder.
- **Open a zipped project:** unpacks to a working folder, then edits there.
- **Export Bundle:** runs the §7 transform and writes `synth_bundle/` (then optionally signs).

---

## 9. Versioning

- `project_schema_version: "2.0.0"` stamped in `project.json`, co-versioned with the bundle schema so
  the two move together. Consumers reject majors they don't support.
- The mirrored bundle-section files keep their own `schema_version` (`2.0.0`) exactly as they do in the
  bundle — the project does not re-version them.

---

## 10. Open / proposed — confirm or adjust

These are sensible defaults I chose rather than leaving blank; flag any you want changed before this is
ratified:

1. **Extension** — both the working folder and the shared zip use **`.satisfy`**. *(Decided.)*
2. **Undo history not persisted** — session-only, not written to the file. *(Proposed.)*
3. **Opening a zipped project** unpacks a working folder *next to the file*. *(Proposed; could be a temp
   dir instead.)*
4. **`manifest.json` / `signatures.json` are generated-only**, never stored in the project. *(Confirm.)*
5. **`sample_map.json` references `sources/` originals in the project**, remapped to FLAC at export.
   *(Confirm.)*
6. **`control_map.json` carries an `assigned_by` flag** in the project, stripped at export. *(Confirm.)*
