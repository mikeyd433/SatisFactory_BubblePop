# BubblePop — Bubble Field handoff (editor / phone-side design)

**Status:** design handoff. The **engine** (`engine.wasm`) is done and is *only* the pop
voice. Everything in this document — spawning, floating/drift, the color→note palette,
tapping, timeouts, the XY pad surface — is the **bubble-field subsystem**, owned by
SatisFactory + `sf_render` + the phone app per `BubblePop_Spec.md` §1 and §7. None of it
lives in the engine.

The point of this doc: enumerate the mechanics the SDK/editor side has to design so that
"bubbles float around the screen and play a note when popped" actually works, and to nail
down the one **seam** between the field and the engine.

---

## 0. The boundary (read this first)

The engine knows nothing about bubbles. It has no concept of color, size, position, screen,
spawn, or timeout. It plays a note when told to. The **entire** interface between the field
and the engine is:

| Direction | Call | Notes |
|---|---|---|
| Field → engine | `note_on(note, velocity, frameOffset)` then `note_off(note, …)` | one pop. `note` 0–127, `velocity` 1–127 (engine clamps `<1`→1). `note_off` is **ignored** (percussive) but send it to honor the contract. `frameOffset` is accepted but currently ignored by the engine. |
| Field → engine | param region write (normalized `0..1`) | the XY pad and any param-bound control. |
| Engine → field | meter channel 0 = peak `|output|` per block | optional global visual reaction. |

So the field's job reduces to: **simulate bubbles, and when one is popped, translate it into
`note_on(note, velocity)`.** Color→note and size→velocity are the two mappings that cross the
seam. Everything else is phone-local.

---

## 1. New element type: the bubble field

There is no existing SatisFactory element that spawns and animates its own objects, so this
is a **new interactive element type** (§7). It owns:

- an update loop (per-frame simulation, dt-based),
- a render pass (draw bubbles via `sf_render`),
- a hit-test/input pass (taps → pops),
- the spawn scheduler and the despawn/timeout logic,
- emission of `note_on/off` on pop (and **silence** on timeout).

Define its authored config (what the editor exposes) and its runtime state (what it
simulates). Suggested split below.

### Per-bubble runtime state
Each live bubble carries:
- `pos` (x, y), `vel` (vx, vy) — screen-space kinematics
- `radius` / `size` — drives velocity at pop time
- `colorId` → resolves to a `note` via the palette
- `birthTime` / `age`, `lifetime` — for the timeout
- `seed`/phase — for per-bubble wobble so they don't move in lockstep
- `state` — `alive | popping | dead`

---

## 2. Spawn system

- **Source:** a point (or edge segment) the bubbles emit from. Spec says "a point on a screen
  edge." Decide representation: fixed point, named edge, or an authorable XY anchor.
- **Rate:** bubbles/second — the **spawn-rate slider** (phone-local control; see §8). Decide
  timing model: fixed interval vs randomized (Poisson) for an organic feel.
- **At-spawn assignment:** pick `colorId` (palette draw — uniform? weighted?), pick `size`
  (random within a range → varies velocity), set initial `vel` (direction + speed), set
  `lifetime`, set wobble seed.
- **Cap:** max concurrent bubbles on screen (perf + playability). Independent of the engine's
  32-voice limit — many bubbles can float; only pops consume voices.

---

## 3. Motion / drift ("float around")

This is the core feel and is entirely undefined by the engine — design it here. Pick a
motion model and expose its knobs:

- **Base drift:** e.g. buoyancy (gentle upward rise) or omnidirectional wander.
- **Wobble:** per-bubble sine/Perlin offset (using the seed) so paths look alive and
  uncorrelated.
- **Optional forces:** light gravity, a "current"/wind vector, edge attraction/repulsion,
  bubble–bubble repulsion (expensive — decide if worth it).
- **Integration:** `pos += vel * dt` each frame; keep it framerate-independent.
- **Boundaries:** what happens at screen edges — wrap, bounce, or drift off and despawn
  (drifting off ≈ a silent timeout).

Decide determinism: seed the RNG if you want reproducible fields (useful for presets/demos).

---

## 4. Pop interaction (tap → note)

- **Hit-test:** map touch point → topmost bubble whose circle contains it.
- **On hit:** compute `note = palette[colorId]`, `velocity = sizeToVel(size)`, emit
  `note_on(note, velocity)` immediately followed by `note_off(note)`. Then transition the
  bubble to `popping` (burst animation) → `dead`.
- **Multi-touch:** simultaneous taps = multiple pops = multiple `note_on`. The engine is
  32-voice with oldest-steal, so spamming is safe; no field-side voice management needed.
- **Feedback:** pop animation + optional haptic. Purely visual; no engine involvement.
- **`frameOffset`:** if the host can place a tap at a sample offset within the audio block,
  pass it for tighter timing. The engine ignores it today, so it's a no-op until/unless the
  engine starts honoring it — safe to always pass 0.

---

## 5. Timeout / silent despawn

- Each bubble has a `lifetime`; if `age >= lifetime` (or it drifts off-screen) and it was
  **not** tapped, remove it **silently** — send **nothing** to the engine. "Silence is free"
  (§2). This is the one rule that's easy to get wrong: only a *tap* emits MIDI; a *timeout*
  must not.
- **Timeout setting** is a phone-local control (§8).

---

## 6. Palette: color→note and size→velocity

Two mappings cross the seam; both are authored here.

- **color → note:** the palette editor window. Each row = a color and the note it plays. The
  engine never sees color — selection is *mediated by the note*. See `SAMPLE_PALETTE.md`.
  - **Constraint:** two colors that map to the **same note** are indistinguishable to the
    engine (and can't pick different samples). Per-color sounds require **distinct notes per
    color**. A true per-color-on-same-note path would need a wire change (e.g. MIDI channel
    per color) — outside the frozen ABI.
- **size → velocity:** bigger bubble = harder hit. Design the curve (linear? eased?) mapping
  bubble radius range → `velocity` 1–127. This feeds `vel→gain` always, and `vel→brightness`
  when the engine's `vel_sense` param is up.
- **(Optional) color → sample:** if pop samples are authored, the editor compiles the palette
  into sample-map zones (one zone per used note); the engine picks the zone by note and blends
  via `sample_mix`. `natural_pitch` (param 11) toggles recorded-pitch vs transpose-to-note.
  Round-robin variation per pop is **not** wired in the engine — add `rr_group`/`rr_index`
  authoring only if you want it.

---

## 7. XY pad (pop_depth / pop_time)

A `phone_ui` layout element with two axes, bound to two **engine params** (these *do* emit to
the param region):

- **X = `pop_time`** (param idx 4): left→right = snappy→slow blip glide (~5→300 ms)
- **Y = `pop_depth`** (param idx 3): up = bigger downward "bloop" (0→~12 semitones)

Unlike the spawn/timeout/palette controls, the XY pad is a normal param-emitting control. It's
a global performance control over the pop voice, independent of any individual bubble.

---

## 8. The key SDK decision: UI-local vs engine-emitting controls

This is the open architectural item flagged in §7. The field has **two classes** of control,
and the SDK needs a clean way to express both:

| Control | Class | Destination |
|---|---|---|
| Pop (tap) | emitting | `note_on/off` → shell/engine |
| XY pad (pop_depth/pop_time) | emitting | param region → engine |
| Spawn-rate slider | **UI-local** | phone behavior only — **must not** emit to the shell |
| Auto-pop timeout | **UI-local** | phone behavior only |
| Color→note palette | **UI-local** | phone behavior only |
| Spawn point / motion knobs | **UI-local** | phone behavior only |

Today's control bindings assume a control emits something to the shell. The bubble-field
controls that shape *phone behavior* (rate, timeout, palette, spawn point, drift) need a
**"UI-local" control binding** — a control that's authorable and persisted but emits nothing
to the engine. **Settling this binding type is the main blocker** for the editor side; pick
the representation before building the field UI.

---

## 9. Visuals, meter, and the bus

- **Rendering:** bubbles drawn via `sf_render` (color, size, transparency, highlight, pop
  burst). Field design owns the art.
- **Meter → visualizer:** the engine writes peak `|output|` to output **channel 0** every
  block. Name it in `bus.json` (e.g. `amp`) and bind it in `vis_config.json` to drive a global
  reaction (screen pulse / glow on loud pops). Optional but cheap and satisfying.
- **DAW UI:** passive visualizer region only — the bubble field is a phone interaction, not a
  DAW control (§5). The DAW shows the meter, not the field.

---

## 10. Bundle ownership (who fills what)

| File | Owner | This subsystem? |
|---|---|---|
| `engine.wasm`, `parameters.json` | engine (done) | no |
| Bubble-field element + spawn/drift/pop/timeout | **editor / phone app** | **yes — new element type** |
| `phone_ui/` (field surface + XY pad) | editor | yes |
| `control_map.json` (incl. UI-local bindings) | editor | yes — needs the §8 decision |
| `instrument/` sample_map + FLAC | editor (optional) | only if pop samples used |
| `visualizer/` + `vis_config.json` | editor | bind meter ch0 |
| `bus.json` | editor | name ch0 (e.g. `amp`) |
| `presets/` | editor | palette + spawn/motion presets |

---

## 11. Open decisions checklist

- [ ] **UI-local control binding** type (the §8 blocker).
- [ ] Spawn source representation (point / edge / authorable anchor) + timing model.
- [ ] Motion model: drift direction, wobble, optional forces, edge behavior, determinism/seed.
- [ ] `size → velocity` curve; bubble size range.
- [ ] Palette draw weighting (uniform vs weighted colors) and max on-screen bubble cap.
- [ ] Whether timeouts/off-screen exits are truly always silent (confirm: yes).
- [ ] Per-color sound strategy given the distinct-note constraint; round-robin if wanted.
- [ ] Whether to drive a global visual from the meter.

---

*Engine seam recap:* spawn/float/timeout/palette/drift are phone-local; a **pop** becomes
`note_on(palette[color], sizeToVel(size))` + `note_off`; a **timeout** sends nothing; the
**XY pad** writes `pop_time`/`pop_depth` to the param region. Keep that line and the field and
engine stay cleanly decoupled.
