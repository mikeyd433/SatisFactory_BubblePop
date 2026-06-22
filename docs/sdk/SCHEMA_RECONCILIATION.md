# Authored-File ↔ Schema Reconciliation (verified)

**Purpose.** Reconcile every file the SatisFactory editor authors against its
schema / spec, field-by-field, and record what is **machine-verified** vs. what
is specified in prose. This takes the conformance picture from "theoretically"
to "verified."

**Verification method.** The editor's *real exported output* is validated against
the JSON schemas in `schema/` using the `json_schema` Dart package, inside the
editor test suite. The schemas themselves (and their example fixtures + negative
cases) are validated by `schema/validate_v2.mjs` (ajv).

**Current status (re-run this session):**
- `cd editor && flutter test` → **+221 / −1** (the −1 is the Windows-only
  `flac.exe` transcode test, expected off-Windows). The 58 schema/section
  conformance tests (`export_test`, `v2_sections_test`, `sample_map_test`,
  `presets_test`, `sections_test`, `project_package_test`) **all pass**.
- `node schema/validate_v2.mjs` → **ALL OK** (6 schemas × fixtures + 7 negative cases).

---

## 0. The one thing to read first: schemas describe the **bundle**, not the project

The `schema/*.schema.json` files are the **bundle** (`synth_bundle/`) contracts.
The `.satisfy` **project** file is a documented **lossless superset**
(`PROJECT_FILE_FORMAT.md` §0, §5, §7): it mirrors the bundle **plus** authoring-only
data the bundle discards. So **do not** validate the `.satisfy` files directly
against these schemas — several intentionally diverge until **Export Bundle**
applies the §7 transform. The verified claim is: **the exported bundle conforms**.
The project→bundle deltas are enumerated per file below.

---

## 1. The 11 authored files

| # | Authored file (project) | Editor source | Bundle schema / spec | Bundle output verified by |
|---|---|---|---|---|
| 1 | `project.json` | `ProjectMeta` (`io/project_meta.dart`) | `PROJECT_FILE_FORMAT.md` §5 (prose; → `manifest.json` at export) | round-trip (`project_package_test`) |
| 2 | `engine/parameters.json` | verbatim `project.parameters` | `PARAM_PROTOCOL.md` (engine contract; write boundary §4) | verbatim-copy test (`export_test`) |
| 3 | `phone_ui/layout.json` | `WorkspaceLayout` → `layout_serializer` | `layout.v2.schema.json` (+ v1) | `export_test` (v1+v2) |
| 4 | `daw_ui/layout.json` | `WorkspaceLayout` → `layout_serializer` | `layout.v2.schema.json` (+ v1) | `export_test` (v1+v2) |
| 5 | `visualizer/vis_config.json` | derived from DAW layout bindings (`visConfigJson`) | `vis_config.v2.schema.json` (+ v1) | `export_test` (v1+v2) |
| 6 | `instrument/sample_map.json` | `SampleMap` (sf_render) | `sample_map.schema.json` | `sample_map_test` |
| 7 | `presets/presets.json` | `Presets` (sf_render) | `presets.schema.json` | `presets_test` |
| 8 | `control_map.json` | **project:** `ControlMap` (`model/project_sections.dart`) · **bundle:** derived `controlMapJson(params)` | `control_map.schema.json` | `export_test` (bundle/derived form) ⚠️ see §3 |
| 9 | `bus.json` | `BusConfig` (`model/project_sections.dart`) | `bus.schema.json` | `v2_sections_test` |
| 10 | `physics.json` | `PhysicsConfig` (`model/project_sections.dart`) | `physics.schema.json` | `v2_sections_test` |
| 11 | `repeaters.json` | `Repeaters` (`model/project_sections.dart`) | `PROJECT_FILE_FORMAT.md` §5 (prose; project-only, flattened/dropped at export) | round-trip (`project_package_test`) |

8 files map to a JSON schema and have their bundle output machine-validated; 3
(`project.json`, `parameters.json`, `repeaters.json`) have **no** JSON schema and
are specified in prose (reconciled field-by-field in §4).

---

## 2. Project → bundle deltas (the §7 transform)

These are the intentional reasons a `.satisfy` file differs from its bundle form:

| File | Delta applied at export |
|---|---|
| `phone_ui` / `daw_ui` layout | editor-only `group` field **stripped** (verified: `export_test` "editor-only group field is stripped"); repeaters flattened to concrete elements **(P3, deferred)**. |
| `instrument/sample_map.json` | zone `sample` paths point at `sources/<orig>` in the project, **remapped** to `samples/<name>.flac` and the originals **transcoded** at export; `declared_pcm_bytes` recomputed. |
| `control_map.json` | project carries the authoring `ControlMap` (+ `assigned_by`); the **bundle's is derived from `parameters`** — they are *different shapes* today. **See §3.** |
| `bus.json` / `physics.json` | **copied verbatim** (the models match the schema 1:1 — aligned this session). |
| `presets` / `vis_config` | copied / derived unchanged. |
| `manifest.json`, `signatures.json` | generated at export/sign; never stored in the project. |

---

## 3. ⚠️ Known divergence — `control_map`

This is the one section whose **authoring model does not match its published
schema**, and the other side should know it:

- **`control_map.schema.json`** (the bundle contract) is
  `{ continuous:[{parameter, mode:cc14|cc7|nrpn, cc_msb/cc_lsb|cc|nrpn}], pads:[{element, note, channel}], arrays:[{parameter, length, index, transport:sysex}] }`.
- The editor's **authored** `ControlMap` model (`model/project_sections.dart`,
  written to the project's `control_map.json`) is the older/simpler
  `{ params:[{id, cc, channel, assigned_by}], pads:[{id, note, channel, assigned_by}] }`.
  It **does not** validate against `control_map.schema.json`.
- The **bundle** `control_map.json` is **derived from `parameters`** at export
  (`io/control_map.dart` → `controlMapJson`): scalars get a deterministic 14-bit
  CC pair (overflow → NRPN), arrays go to `arrays[]` as SysEx. **That** derived
  form is schema-valid and verified (`export_test` "control_map.json is exported
  and validates against its schema").

**Net:** authored CC/pad overrides currently **do not reach the bundle** — the
bundle control_map is fully derived (recorded decision: "keep main's derived v2
control_map; defer authored-override export"). Aligning the authored `ControlMap`
model to the v2 `continuous/pads/arrays` shape (the same kind of DRAFT→schema fix
just done for `bus`/`physics`) is the **next reconciliation candidate**.

---

## 4. Field-by-field — the 3 schema-less (prose-spec) files

### `project.json` — vs `PROJECT_FILE_FORMAT.md` §5
`ProjectMeta.toJson` emits exactly the §5 fields:

| Field | Type | §5 |
|---|---|---|
| `project_schema_version` | `"2.0.0"` | ✅ co-versioned with bundle (§9) |
| `identity.bundle_id` / `identity.bundle_version` | string | ✅ draft of `manifest.json` |
| `engine_provenance` *(omitted until engine-import)* `{source, abi_version, parameters_sha256, imported_at}` | object | ✅ §4/§5 |
| `editor_state` `{active_workspace, viewport_preview, theme, last_selection}` | object | ✅ §5 (undo history deliberately **not** persisted, §6/§10) |

At export, `identity` → `manifest.json`; `engine_provenance` + `editor_state` are dropped (§7). **Conforms.**

### `engine/parameters.json` — vs `PARAM_PROTOCOL.md` (engine lane)
The editor **does not author** this file's shape — it's the engine's contract
(`PARAM_PROTOCOL.md`), brought in at engine-import and **copied verbatim** to the
bundle (write boundary §4). Verified the editor passes it through byte-for-byte
(`export_test` "parameters.json is a verbatim copy of the project parameters").
The editor *binds to* parameter ids/indices but never rewrites them. **Conforms
by non-modification.**

### `repeaters.json` — vs `PROJECT_FILE_FORMAT.md` §5
`Repeaters.toJson` → `{schema_version, repeaters:[…]}`, each `RepeaterDef`:

| Field | Type | §5 |
|---|---|---|
| `id` | string | ✅ |
| `workspace` | `phone_ui` \| `daw_ui` | ✅ |
| `count` | int | ✅ "stamped out count times" |
| `template_element_id` | string? | ✅ "the template" |
| `auto_bind` | `{key: target}` e.g. `{pad: "pad[i]"}` | ✅ "array-indexed auto-binding rule" |

Project-only; at export it is resolved to concrete elements + bindings and
dropped (§7). **Flatten-at-export is P3 (deferred)** — today `repeaters.json`
is carried as editable project data and simply not emitted into the bundle.
**Conforms (project shape); flatten pending.**

---

## 5. How to re-verify

```
cd editor && flutter test          # editor output vs schemas (json_schema)
node schema/validate_v2.mjs        # schemas + fixtures + negative cases (ajv)
```

Toolchain: Flutter **3.44.2** (= Dart 3.12.2). On Claude Code web this is
provisioned automatically by `.claude/hooks/session-start.sh`; `validate_v2.mjs`
needs `npm install` in `schema/` once (ajv).

## 6. Summary

- **8 / 11** authored files have their **bundle output** machine-validated against
  a JSON schema; all green.
- **`bus` / `physics`** were realigned to their published schemas this session.
- **`control_map`** is the one **known divergence**: the authored model predates
  the v2 schema; the bundle form is derived and valid (§3). Aligning the authoring
  model is the recommended next step.
- **3 / 11** files (`project.json`, `parameters.json`, `repeaters.json`) have no
  JSON schema and match their prose specs field-by-field (§4).
