// Ad-hoc validator for the v2 cartridge-era schemas against their example fixtures.
// Run: node validate_v2.mjs   (from schema/, with `npm install` done so ajv is present)
import Ajv from "ajv/dist/2020.js";
import { readFileSync } from "node:fs";

const ajv = new Ajv({ allErrors: true, strict: false });

// Compile each schema once, reuse for positive + negative checks (ajv rejects duplicate $id).
const validators = {};
for (const schema of [
  "sample_map.schema.json",
  "control_map.schema.json",
  "presets.schema.json",
  "bus.schema.json",
  "physics.schema.json",
  "vis_config.v2.schema.json",
]) {
  validators[schema] = ajv.compile(JSON.parse(readFileSync(schema, "utf8")));
}

const cases = [
  { schema: "sample_map.schema.json", fixture: "examples/sample_map.json" },
  { schema: "control_map.schema.json", fixture: "examples/control_map.json" },
  { schema: "presets.schema.json", fixture: "examples/presets.json" },
  { schema: "bus.schema.json", fixture: "examples/bus.json" },
  { schema: "physics.schema.json", fixture: "examples/physics.json" },
  { schema: "vis_config.v2.schema.json", fixture: "examples/vis_config.v2.json" },
];

let failed = 0;
for (const { schema, fixture } of cases) {
  const data = JSON.parse(readFileSync(fixture, "utf8"));
  const validate = validators[schema];
  const ok = validate(data);
  if (ok) {
    console.log(`PASS  ${fixture}  against  ${schema}`);
  } else {
    failed++;
    console.log(`FAIL  ${fixture}  against  ${schema}`);
    console.log(JSON.stringify(validate.errors, null, 2));
  }
}

// Negative checks: each should be REJECTED.
const negatives = [
  {
    schema: "control_map.schema.json",
    name: "cc14 missing cc_lsb",
    data: { schema_version: "2.0.0", continuous: [{ parameter: "x", mode: "cc14", cc_msb: 1 }], pads: [], arrays: [] },
  },
  {
    schema: "control_map.schema.json",
    name: "array param missing index",
    data: { schema_version: "2.0.0", continuous: [], pads: [], arrays: [{ parameter: "seq", length: 8, transport: "sysex" }] },
  },
  {
    schema: "sample_map.schema.json",
    name: "sustain loop with null loop_start",
    data: {
      schema_version: "2.0.0", declared_pcm_bytes: 0,
      zones: [{
        id: "z", sample: "s.flac", root_note: 60, key_low: 60, key_high: 60,
        vel_low: 1, vel_high: 127, loop_mode: "sustain", loop_start: null, loop_end: null,
        start_trim: 0, gain: 1.0, choke_group: 0, rr_group: 0, rr_index: 0,
      }],
    },
  },
  {
    schema: "presets.schema.json",
    name: "preset value out of 0..1 range",
    data: {
      schema_version: "2.0.0", categories: ["Bass"],
      presets: [{ id: "p", name: "n", category: "Bass", values: { drive: 1.5 } }],
    },
  },
  {
    schema: "bus.schema.json",
    name: "engine_output channel missing index",
    data: {
      schema_version: "2.0.0",
      channels: [{ id: "amp", name: "Amp", source: "engine_output" }],
    },
  },
  {
    schema: "physics.schema.json",
    name: "physics reserved must be true",
    data: { schema_version: "2.0.0", objects: [], solvers: [], reserved: false },
  },
  {
    schema: "vis_config.v2.schema.json",
    name: "binding with both parameter and channel set",
    data: {
      schema_version: "2.0.0",
      regions: {
        r: {
          model: "m.glb",
          bindings: [{ target: "t", target_type: "shape_key", parameter: "p", channel: "amp", range: [0.0, 1.0] }],
        },
      },
    },
  },
];

for (const { schema, name, data } of negatives) {
  const validate = validators[schema];
  const ok = validate(data);
  if (!ok) {
    console.log(`PASS  (correctly rejected) ${name}`);
  } else {
    failed++;
    console.log(`FAIL  (should have rejected) ${name}`);
  }
}

console.log(failed === 0 ? "\nALL OK" : `\n${failed} FAILURE(S)`);
process.exit(failed === 0 ? 0 : 1);
