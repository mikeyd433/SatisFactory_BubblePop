# SatisFactory — `layout.json` Schema (v1.0.0)

**Status:** Locked contract. Both SatisFactory (the editor/exporter) and the VST3 shell (the
runtime consumer) implement against this document. Treat it as the source of truth; the
companion `layout.schema.json` and `vis_config.schema.json` are machine-validatable mirrors of it.

One `layout.json` is generated per workspace (`phone_ui/layout.json` and `daw_ui/layout.json`).

---

## Locked design decisions

These decisions shape every field below. Recorded here so future edits don't silently reverse them.

| # | Decision | Choice |
|---|----------|--------|
| 1 | Coordinate origin | Top-left of canvas, **y-axis points down** |
| 2 | Element anchor | `(x, y)` is the element's **top-left corner**; width/height extend right and down |
| 3 | Geometry units | Fractions `0.0–1.0` of the **reference canvas** (see `canvas`) |
| 4 | Aspect handling | Reference dimensions stored; runtime **fits-and-letterboxes** to preserve proportions |
| 5 | Button states | Each state has a `value_range`; runtime shows the state whose range contains the param value |
| 6 | Indicator light | `threshold` + `comparison` direction; MIDI `note` for note-trigger mode |
| 7 | Versioning | Root `schema_version` present from v1 |
| 8 | Unassigned/missing | Always **explicit `null`** — the key is present, never omitted, never `""` |
| 9 | Groups | **Editor-only.** Never exported. No `group` field appears in `layout.json` |
| 10 | Export shape | `layout.json` is a **stripped subset** of the `project.json` `layouts` block (runtime fields only) |
| 11 | Visualizer | **Multiple regions** allowed; one `visualizer/` folder, `vis_config.json` **keyed by region id** |
| 12 | Range mapping | `range: [min, max]` — **`min > max` is allowed** and means the control is inverted |

> **Boundary reminder:** Claude Code writes only the `parameters` block of `project.json`.
> SatisFactory writes only the `layouts` block. An element's `range: [min, max]` is a *sub-mapping*
> that lives in `layouts` (SatisFactory's territory); the parameter's canonical `range`/`default`
> lives in the `parameters` block (Claude Code's territory). They are distinct and never overlap.

---

## Root object

```json
{
  "schema_version": "1.0.0",
  "workspace": "phone_ui",
  "canvas": {
    "reference_width": 1080,
    "reference_height": 2400,
    "background": "background.png"
  },
  "elements": [ /* see element types */ ]
}
```

| Field | Type | Notes |
|-------|------|-------|
| `schema_version` | string | Semver. `"1.0.0"` for this revision. Consumers reject majors they don't support. |
| `workspace` | enum | `"phone_ui"` or `"daw_ui"`. Determines which element types are legal (see below). |
| `canvas.reference_width` | integer ≥ 1 | Authored canvas width in px. The aspect ratio is what matters at runtime. |
| `canvas.reference_height` | integer ≥ 1 | Authored canvas height in px. |
| `canvas.background` | string \| null | Background PNG filename (in this workspace's `assets/`), or `null` for none. |
| `elements` | array | Z-ordered by each element's `layer` (ascending = drawn later = on top). |

**Letterboxing rule:** the runtime scales the reference canvas uniformly to fit the device/plugin
viewport, centering and letterboxing any leftover space. All element fractions are resolved against
the *fitted* reference rectangle, so proportions (round knobs, square pads) are preserved.

**Workspace-restricted element types:**
- `phone_ui` allows: `button`, `switch`, `xy_pad`, `swipe_zone`, `slider`, `indicator_light`
- `daw_ui` allows: `button`, `switch`, `indicator_light`, `visualizer_region`

---

## Shared element fields

Every element, regardless of type, carries these. (Editor-only fields like `group` are **not** here —
they never leave `project.json`.)

| Field | Type | Notes |
|-------|------|-------|
| `id` | string | Stable, unique within the workspace. e.g. `"elem_001"`. Also the region key for visualizers. |
| `type` | enum | One of the seven type strings below. |
| `name` | string | Human label; carried through for debugging/inspection. |
| `x`, `y` | number 0.0–1.0 | Top-left corner of the element, as a fraction of the reference canvas. |
| `width`, `height` | number 0.0–1.0 | Size as a fraction of the reference canvas. |
| `layer` | integer | Z-order. Lower draws first (behind); higher draws on top. |

### Shared sub-objects

**`transition`** (button, switch):
```json
{ "type": "instant" }
// or
{ "type": "crossfade", "duration_ms": 80 }
```
`duration_ms` is required for `crossfade`, forbidden for `instant`.

**`range`** (axis/slider/swipe mappings): a 2-element number array `[min, max]`.
`min > max` is legal and inverts the control. No clamping of ordering is enforced.
**Values are in the parameter's normalized `0.0–1.0` space, not engine units** — the phone maps touch
travel into this range and sends a normalized value; the engine does its own unit scaling. (This is
why an inverted mapping like `[1.0, 0.0]` is meaningful.)

**`axis`** (xy_pad, both-direction swipe_zone):
```json
{ "parameter": "filter_cutoff", "range": [0.0, 1.0] }
```
`parameter` is the bound parameter id, or `null` when unassigned.

---

## Element types

### `button`
```json
{
  "id": "elem_002",
  "type": "button",
  "name": "Power",
  "x": 0.8, "y": 0.1, "width": 0.1, "height": 0.1,
  "layer": 1,
  "trigger_mode": "toggle",
  "parameter": "power",
  "transition": { "type": "crossfade", "duration_ms": 80 },
  "states": [
    { "name": "idle",    "asset": "power_off.png", "value_range": [0.0, 0.5] },
    { "name": "pressed", "asset": "power_on.png",  "value_range": [0.5, 1.0] }
  ]
}
```
| Field | Type | Notes |
|-------|------|-------|
| `trigger_mode` | enum | `"momentary"` or `"toggle"`. |
| `parameter` | string \| null | Bound parameter id, or `null`. |
| `transition` | transition | See shared sub-objects. |
| `states` | array | One or more states. Each: `name` (string), `asset` (string \| null), `value_range` ([min, max]). |

**State selection:** the runtime displays the state whose `value_range` contains the current
parameter value. Ranges should tile `[0.0, 1.0]` contiguously; selection is lower-inclusive,
upper-exclusive, with the final state upper-inclusive. Custom states are just additional entries
with their own sub-ranges.

### `switch`
```json
{
  "id": "elem_010",
  "type": "switch",
  "name": "Sync",
  "x": 0.1, "y": 0.5, "width": 0.08, "height": 0.08,
  "layer": 2,
  "parameter": "sync_on",
  "transition": { "type": "instant" },
  "states": [
    { "name": "off", "asset": "sync_off.png", "value_range": [0.0, 0.5] },
    { "name": "on",  "asset": "sync_on.png",  "value_range": [0.5, 1.0] }
  ]
}
```
Two or more states. Always toggle behavior. State selection works exactly like `button` (by
`value_range`); a plain switch has the two `off`/`on` states shown, while a multi-frame switch
adds further value-range states. Otherwise identical to `button` minus `trigger_mode`.

### `xy_pad` *(phone only)*
```json
{
  "id": "elem_001",
  "type": "xy_pad",
  "name": "Main XY",
  "x": 0.1, "y": 0.2, "width": 0.4, "height": 0.4,
  "layer": 0,
  "background_asset": "xy_bg.png",
  "thumb_asset": "xy_thumb.png",
  "x_axis": { "parameter": "filter_cutoff",    "range": [0.0, 1.0] },
  "y_axis": { "parameter": "filter_resonance", "range": [0.0, 1.0] },
  "boundary": "clamp",
  "return_to_center": true
}
```
| Field | Type | Notes |
|-------|------|-------|
| `background_asset` | string \| null | Pad background PNG. |
| `thumb_asset` | string \| null | Cursor/thumb PNG. |
| `x_axis`, `y_axis` | axis | `{ parameter, range }`. |
| `boundary` | enum | `"clamp"` or `"wrap"`. |
| `return_to_center` | boolean | Snap thumb to center on release. |

### `swipe_zone` *(phone only)*
```json
{
  "id": "elem_003",
  "type": "swipe_zone",
  "name": "Pitch Swipe",
  "x": 0.0, "y": 0.7, "width": 1.0, "height": 0.3,
  "layer": 0,
  "direction": "horizontal",
  "asset": null,
  "sensitivity": 1.0,
  "parameter": "osc_pitch",
  "range": [0.0, 1.0],
  "x_axis": null,
  "y_axis": null
}
```
| Field | Type | Notes |
|-------|------|-------|
| `direction` | enum | `"horizontal"`, `"vertical"`, or `"both"`. |
| `asset` | string \| null | Optional zone graphic; `null` = invisible touch zone. |
| `sensitivity` | number | Travel-to-value gain. |
| `parameter` | string \| null | Single-axis binding (used when direction is `horizontal`/`vertical`). `null` otherwise. |
| `range` | range \| null | Single-axis mapping. `null` when direction is `both`. |
| `x_axis`, `y_axis` | axis \| null | Used **only** when `direction` is `"both"`; otherwise both `null`. |

> Single-axis swipes use `parameter` + `range` (and leave `x_axis`/`y_axis` null). A `both`-direction
> swipe uses `x_axis` + `y_axis` (and leaves `parameter`/`range` null). This split keeps each shape
> unambiguous for the runtime.

### `slider` *(phone only)*
```json
{
  "id": "elem_004",
  "type": "slider",
  "name": "Volume",
  "x": 0.9, "y": 0.2, "width": 0.05, "height": 0.6,
  "layer": 1,
  "track_asset": "slider_track.png",
  "handle_asset": "slider_handle.png",
  "orientation": "vertical",
  "parameter": "volume",
  "range": [0.0, 1.0],
  "return_to_default": false
}
```
| Field | Type | Notes |
|-------|------|-------|
| `track_asset` | string \| null | Track PNG. |
| `handle_asset` | string \| null | Handle PNG. |
| `orientation` | enum | `"horizontal"` or `"vertical"`. |
| `parameter` | string \| null | Bound parameter id. |
| `range` | range | Travel mapping (`min > max` inverts). |
| `return_to_default` | boolean | Snap to the parameter default on release. |

### `indicator_light`
```json
{
  "id": "elem_005",
  "type": "indicator_light",
  "name": "Clip LED",
  "x": 0.05, "y": 0.05, "width": 0.04, "height": 0.04,
  "layer": 3,
  "trigger_type": "parameter_threshold",
  "parameter": "output_level",
  "threshold": 0.9,
  "comparison": "above",
  "note": null,
  "states": [
    { "name": "off", "asset": "led_off.png" },
    { "name": "on",  "asset": "led_on.png" }
  ]
}
```
| Field | Type | Notes |
|-------|------|-------|
| `trigger_type` | enum | `"parameter_threshold"` or `"note"`. |
| `parameter` | string \| null | Bound parameter (threshold mode); `null` in note mode. |
| `threshold` | number \| null | Trip point (threshold mode); `null` in note mode. |
| `comparison` | enum | `"above"` or `"below"` — light is `on` when value is above/below `threshold`. |
| `note` | integer 0–127 \| null | MIDI note (note mode); `null` in threshold mode. |
| `states` | array | **Plain mode:** two states `off`/`on`, each `{ name, asset }` (no `value_range`) — the runtime shows `on` when triggered by `threshold`/`note`. **Multi-frame mode:** two or more states that each carry a `value_range` (like `button`); when any state has a `value_range` the runtime selects the frame by `parameter` value and ignores `threshold`/`note`. |

**Mode selection rule:** if any state carries a `value_range`, the indicator is a value-windowed
multi-frame animation (frame chosen by `parameter` value, half-open `[min, max)` with the final
frame upper-inclusive, exactly like `button`); otherwise it is the legacy binary off/on driven by
`threshold`+`comparison` (or `note`). Existing two-state indicators have no `value_range` and are
unaffected.

### `visualizer_region` *(DAW only)*
```json
{
  "id": "elem_007",
  "type": "visualizer_region",
  "name": "Face Mesh",
  "x": 0.2, "y": 0.2, "width": 0.6, "height": 0.5,
  "layer": 0,
  "model": "region_01.glb"
}
```
| Field | Type | Notes |
|-------|------|-------|
| `model` | string | `.glb` filename under `visualizer/`. |

The element carries only geometry + its model reference. The audio-reactive bindings live in
`vis_config.json`, **keyed by this element's `id`** (see below).

---

## `vis_config.json` (v1.0.0)

One file per bundle at `visualizer/vis_config.json`. The `.glb` files referenced by each region sit
alongside it in the same `visualizer/` folder.

```json
{
  "schema_version": "1.0.0",
  "regions": {
    "elem_007": {
      "model": "region_01.glb",
      "bindings": [
        { "target": "mouth_open", "target_type": "shape_key", "parameter": "amplitude",     "range": [0.0, 1.0] },
        { "target": "spin",       "target_type": "animation", "parameter": "filter_cutoff", "range": [0.0, 1.0] }
      ]
    }
  }
}
```
| Field | Type | Notes |
|-------|------|-------|
| `schema_version` | string | Semver, matches `layout.json`. |
| `regions` | object | Keyed by the `visualizer_region` element `id`. |
| `regions[id].model` | string | `.glb` filename (matches the element's `model`). |
| `regions[id].bindings` | array | Audio mappings. |
| binding `.target` | string | Blender shape key or animation name. |
| binding `.target_type` | enum | `"shape_key"` or `"animation"`. |
| binding `.parameter` | string \| null | Audio parameter id from the `parameters` block. |
| binding `.range` | range | Value-to-deformation mapping (`min > max` inverts). |

---

## Bundle layout (recap)

```
synth_bundle/
├── engine.wasm              — engine build; not touched by SatisFactory
├── manifest.json            — packaging/engine side; bundle_id + bundle_version; not touched by SatisFactory
├── parameters.json          — read-only copy of project.json `parameters` (for VST3 host registration)
├── signatures.json          — signed SHA-256 hash-manifest (see docs/BUNDLE_SIGNING.md)
├── phone_ui/
│   ├── layout.json
│   └── assets/
├── daw_ui/
│   ├── layout.json
│   └── assets/
└── visualizer/
    ├── region_01.glb        — one .glb per visualizer region
    ├── region_02.glb
    └── vis_config.json      — keyed by region id
```

> **`parameters.json`** is a verbatim, read-only copy of the `parameters` block that Claude Code
> authors in `project.json`. SatisFactory *copies* it on export (it does not author it, so the
> layouts/parameters write boundary holds). The VST3 uses it to register parameters with the DAW host
> (names, defaults, step counts) and to know the id set. Runtime control values stay normalized
> `0.0–1.0`; the engine performs engine-unit scaling. **`engine.wasm` and `manifest.json` are merged
> in by the separate packaging step, not by SatisFactory.**
