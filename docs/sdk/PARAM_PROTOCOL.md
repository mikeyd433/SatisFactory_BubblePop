# SatisFactory — Parameter Protocol (v1.0.0)

**Status:** Locked semantic layer. Defines how parameter control values travel between the **native
phone app** and the **VST3 shell**. Transport is **OSC-over-UDP**.

This protocol is the runtime counterpart to the `parameters` block of `project.json` and the
parameter bindings in `layout.json`. Parameter ids on the wire are byte-for-byte the ids defined by
Claude Code in the `parameters` block.

---

## Transport

- **OSC 1.0 messages over UDP**, on the LAN or loopback between the native phone app and the VST3.
- UDP is connectionless and lossy; the message model below is designed so loss/reorder self-heals.
- **Two UDP ports**, one per direction (phone→VST3 and VST3→phone). Defaults are documented but the
  final values are negotiated during pairing (see the handshake spec — separate document).

> **Platform note:** OSC-over-UDP requires a native phone app (Android/iOS). A PWA cannot open raw
> UDP sockets; if the platform ever changes to PWA, only this transport layer changes — the message
> model below is transport-agnostic and stays as-is.

---

## Value encoding

- **Every parameter value on the wire is a normalized `float32` in `[0.0, 1.0]`** — the parameter's
  own normalized range, which is also how VST3 represents parameters internally.
- Receivers **clamp** out-of-range values to `[0.0, 1.0]`.

### Division of labor (who maps what)

| Stage | Owner | Mapping |
|-------|-------|---------|
| Touch travel → normalized value | **Phone app** | Control travel `0..1` → element `range: [min, max]` from `layout.json` (honoring `min > max` inversion) → normalized parameter value. |
| Normalized value → engine units | **VST3 shell** | Normalized `0..1` → engine units via the parameter's canonical `range`/type from `parameters`; int/enum params quantized to their step count. |

This keeps the wire contract simple (always normalized `0..1`) and preserves the existing write
boundary: element `range` mapping is a layout concern (phone-side), parameter canonical range is a
`parameters` concern (VST3-side).

---

## Message types

| Address | Type tag / args | Direction | Purpose |
|---------|-----------------|-----------|---------|
| `/sf/param/<id>` | `,f` value | phone → VST3 | Set one parameter, absolute, normalized. |
| *(OSC bundle of `/sf/param/<id>` messages)* | — | phone → VST3 | Atomic multi-parameter gesture (e.g. XY pad x+y) applied on the same audio block. Use an OSC bundle with a time tag. |
| `/sf/sync` | *(none)* | VST3 → phone | Request a full snapshot of all current parameter values. |
| `/sf/ping` | `,i` token | either | Liveness probe. |
| `/sf/pong` | `,i` token | either | Liveness reply (echo token). |
| `/sf/feedback/<id>` | `,f` value | VST3 → phone | Reflect an engine/host/automation-driven parameter change back to phone controls. |
| `/sf/note` | `,i` note `,i` on/off `,i` velocity | VST3 → phone | Note on/off event so phone Indicator Lights in `note` mode can react. |

`<id>` is the exact parameter id from `project.json` `parameters`. Bundles SHOULD be used whenever a
single gesture changes more than one parameter, so they land atomically.

> **Feedback is part of v1.** Phone-side passive elements need it: an Indicator Light in
> `parameter_threshold` mode tracks `/sf/feedback/<id>`; in `note` mode it tracks `/sf/note`. Without
> this channel a phone indicator light would have nothing to react to (the phone has no audio/MIDI of
> its own).

> **DAW-UI controls act in-process.** Buttons/switches in the *DAW UI* are rendered and handled by the
> VST3 itself and set engine parameters directly — they do **not** use this OSC protocol. Only
> *phone-UI* controls use OSC over the network.

---

## Reliability semantics

The protocol tolerates UDP loss and reordering without a reliable channel:

1. **Absolute values only — never deltas.** A dropped or reordered packet self-heals on the next
   update for that parameter.
2. **Continuous controls** (slider, XY pad, swipe): send-on-change, throttled to ~90–120 Hz,
   latest-value-wins.
3. **Discrete controls** (button, switch): a single dropped toggle would otherwise stick, so send
   each discrete change as a short burst (≈3×) **and** include it in the periodic snapshot.
4. **Periodic full-state snapshot** at a low rate (≈ every 500 ms) heals any lingering desync.
   `/sf/sync` forces a snapshot on demand (e.g. when the VST3 instantiates or reconnects).
5. **Optional per-address sequence counter** (uint32): the receiver keeps the last-seen counter per
   address and discards a stale reordered packet. Implementations MAY omit this and rely on
   latest-value-wins + snapshots.

---

## Direction & versioning

- **v1.0.0:** phone → VST3 control (`/sf/param/<id>`, bundles, `/sf/sync`, `/sf/ping`, `/sf/pong`)
  **and** VST3 → phone feedback (`/sf/feedback/<id>`, `/sf/note`).
- **`protocol_version`** versions this OSC wire protocol and evolves **independently** of the bundle
  file-format `schema_version` and of a bundle's content `bundle_version`. It is exchanged during the
  handshake (see `docs/HANDSHAKE.md`); a protocol *major* mismatch is rejected.

---

## Open follow-ups (do not block this spec)

- Port defaults + negotiation are finalized in the pairing/handshake spec.
- Decide whether the per-address sequence counter is mandatory or optional at implementation time.
