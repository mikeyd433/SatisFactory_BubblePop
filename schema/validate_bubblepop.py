#!/usr/bin/env python3
"""Dependency-free conformance check for the BubblePop.satisfy project package.

Validates each authored file against the vendored v2 bundle schemas (schema/*.schema.json),
honoring the documented project↔bundle deltas in docs/sdk/SCHEMA_RECONCILIATION.md:
  - control_map.json is checked in its PROJECT authoring form (params/pads + assigned_by),
    which intentionally differs from the bundle schema; the DERIVED bundle form is also
    checked against control_map.schema.json.
  - sample_map.json references sources/*.wav (remapped to samples/*.flac at export).
  - project.json / parameters.json / repeaters.json have no JSON schema; checked vs prose.

The bundled JSON-Schema engine is a draft-2020-12 SUBSET; it SELF-TESTS against the official
example fixtures (must pass) and negative cases (must fail) before trusting any result.

Run:  python3 schema/validate_bubblepop.py      (no npm / no network needed)
"""
import json, re, sys, os, hashlib

HERE = os.path.dirname(os.path.abspath(__file__))
EX   = os.path.join(HERE, "examples")
PKG  = os.path.normpath(os.path.join(HERE, "..", "BubblePop.satisfy"))


class V:
    """Minimal JSON-Schema (draft 2020-12 subset) validator. Returns (errors, evaluated_props)."""
    def __init__(self, root): self.root = root
    def resolve(self, ref):
        node = self.root
        for part in ref[2:].split("/"): node = node[part]
        return node
    def validate(self, schema, inst, path="$"):
        errs, evaluated = [], set()
        if schema is True or schema == {}: return errs, evaluated
        if schema is False: return [f"{path}: schema false"], evaluated
        if "$ref" in schema:
            e, ev = self.validate(self.resolve(schema["$ref"]), inst, path); errs += e; evaluated |= ev
        if "type" in schema and not self._type_ok(schema["type"], inst):
            errs.append(f"{path}: type != {schema['type']} (got {type(inst).__name__})")
        if "const" in schema and inst != schema["const"]:
            errs.append(f"{path}: const != {schema['const']!r}")
        if "enum" in schema and inst not in schema["enum"]:
            errs.append(f"{path}: {inst!r} not in enum {schema['enum']}")
        if "pattern" in schema and isinstance(inst, str) and not re.search(schema["pattern"], inst):
            errs.append(f"{path}: {inst!r} !~ /{schema['pattern']}/")
        if isinstance(inst, (int, float)) and not isinstance(inst, bool):
            if "minimum" in schema and inst < schema["minimum"]: errs.append(f"{path}: {inst} < {schema['minimum']}")
            if "maximum" in schema and inst > schema["maximum"]: errs.append(f"{path}: {inst} > {schema['maximum']}")
        if isinstance(inst, list):
            if "minItems" in schema and len(inst) < schema["minItems"]: errs.append(f"{path}: <minItems")
            if "maxItems" in schema and len(inst) > schema["maxItems"]: errs.append(f"{path}: >maxItems")
            if "items" in schema:
                for i, it in enumerate(inst):
                    e, _ = self.validate(schema["items"], it, f"{path}[{i}]"); errs += e
        if isinstance(inst, dict):
            props = schema.get("properties", {})
            for k in schema.get("required", []):
                if k not in inst: errs.append(f"{path}: missing required '{k}'")
            for k, sub in props.items():
                if k in inst:
                    e, _ = self.validate(sub, inst[k], f"{path}.{k}"); errs += e; evaluated.add(k)
            ap = schema.get("additionalProperties", None)
            if ap is False:
                for k in inst:
                    if k not in props: errs.append(f"{path}: additionalProperty '{k}' not allowed")
            elif isinstance(ap, dict):
                for k in inst:
                    if k not in props:
                        e, _ = self.validate(ap, inst[k], f"{path}.{k}"); errs += e; evaluated.add(k)
        for kw in ("allOf", "anyOf", "oneOf"):
            if kw in schema:
                results = [self.validate(s, inst, path) for s in schema[kw]]
                oks = [(e, ev) for (e, ev) in results if not e]
                if kw == "allOf":
                    for e, ev in results: errs += e; evaluated |= ev
                elif kw == "anyOf":
                    if not oks: errs.append(f"{path}: anyOf: none matched")
                    else: evaluated |= oks[0][1]
                elif kw == "oneOf":
                    if len(oks) != 1: errs.append(f"{path}: oneOf: matched {len(oks)} (need 1)")
                    else: evaluated |= oks[0][1]
        if "not" in schema:
            e, _ = self.validate(schema["not"], inst, path)
            if not e: errs.append(f"{path}: 'not' subschema unexpectedly matched")
        if "if" in schema:
            e, _ = self.validate(schema["if"], inst, path)
            if not e and "then" in schema:
                te, tev = self.validate(schema["then"], inst, path); errs += te; evaluated |= tev
            elif e and "else" in schema:
                ee, eev = self.validate(schema["else"], inst, path); errs += ee; evaluated |= eev
        if isinstance(inst, dict) and schema.get("unevaluatedProperties", None) is False:
            for k in inst:
                if k not in evaluated: errs.append(f"{path}: unevaluatedProperty '{k}' not allowed")
        return errs, evaluated
    def _type_ok(self, t, inst):
        if isinstance(t, list): return any(self._type_ok(x, inst) for x in t)
        return {"null": inst is None, "boolean": isinstance(inst, bool),
                "integer": isinstance(inst, int) and not isinstance(inst, bool),
                "number": isinstance(inst, (int, float)) and not isinstance(inst, bool),
                "string": isinstance(inst, str), "object": isinstance(inst, dict),
                "array": isinstance(inst, list)}.get(t, True)


def load(p): return json.load(open(p))
def sch(name): return load(os.path.join(HERE, name))

FAIL = {"n": 0}
def check(schema_file, data, label):
    errs, _ = V(sch(schema_file)).validate(sch(schema_file), data)
    print(f"  {'PASS' if not errs else 'FAIL'}  {label}")
    for e in errs[:15]: print(f"        - {e}")
    if errs: FAIL["n"] += 1
    return not errs
def assert_(cond, label):
    print(f"  {'PASS' if cond else 'FAIL'}  {label}")
    if not cond: FAIL["n"] += 1
    return cond


def self_test():
    print("== SELF-TEST: official fixtures (must PASS) ==")
    for s, fx in [("sample_map.schema.json","sample_map.json"),("control_map.schema.json","control_map.json"),
                  ("presets.schema.json","presets.json"),("bus.schema.json","bus.json"),
                  ("physics.schema.json","physics.json"),("vis_config.v2.schema.json","vis_config.v2.json"),
                  ("layout.v2.schema.json","phone_ui.layout.json"),("layout.v2.schema.json","daw_ui.layout.json")]:
        check(s, load(os.path.join(EX, fx)), f"{fx} vs {s}")
    print("== SELF-TEST: negative cases (must FAIL) ==")
    negs = [
        ("control_map.schema.json","cc14 missing cc_lsb",{"schema_version":"2.0.0","continuous":[{"parameter":"x","mode":"cc14","cc_msb":1}],"pads":[],"arrays":[]}),
        ("sample_map.schema.json","sustain loop null start",{"schema_version":"2.0.0","declared_pcm_bytes":0,"zones":[{"id":"z","sample":"s.flac","root_note":60,"key_low":60,"key_high":60,"vel_low":1,"vel_high":127,"loop_mode":"sustain","loop_start":None,"loop_end":None,"start_trim":0,"gain":1.0,"choke_group":0,"rr_group":0,"rr_index":0}]}),
        ("presets.schema.json","value out of range",{"schema_version":"2.0.0","categories":["B"],"presets":[{"id":"p","name":"n","category":"B","values":{"d":1.5}}]}),
        ("bus.schema.json","engine_output missing index",{"schema_version":"2.0.0","channels":[{"id":"amp","name":"Amp","source":"engine_output"}]}),
        ("physics.schema.json","reserved must be true",{"schema_version":"2.0.0","objects":[],"solvers":[],"reserved":False}),
        ("vis_config.v2.schema.json","binding both parameter+channel",{"schema_version":"2.0.0","regions":{"r":{"model":"m.glb","bindings":[{"target":"t","target_type":"shape_key","parameter":"p","channel":"amp","range":[0.0,1.0]}]}}}),
    ]
    for s, name, data in negs:
        errs, _ = V(sch(s)).validate(sch(s), data)
        ok = bool(errs)
        print(f"  {'PASS (rejected)' if ok else 'FAIL (accepted!)'}  {name}")
        if not ok: FAIL["n"] += 1


def validate_package():
    print("== BubblePop.satisfy: schema-backed files ==")
    check("sample_map.schema.json", load(f"{PKG}/instrument/sample_map.json"), "instrument/sample_map.json")
    check("sample_map.schema.json", load(f"{PKG}/instrument/sample_map.percolor.json"), "instrument/sample_map.percolor.json")
    check("presets.schema.json", load(f"{PKG}/presets/presets.json"), "presets/presets.json")
    check("bus.schema.json", load(f"{PKG}/bus.json"), "bus.json")
    check("physics.schema.json", load(f"{PKG}/physics.json"), "physics.json")
    check("vis_config.v2.schema.json", load(f"{PKG}/visualizer/vis_config.json"), "visualizer/vis_config.json")
    check("layout.v2.schema.json", load(f"{PKG}/phone_ui/layout.json"), "phone_ui/layout.json")
    check("layout.v2.schema.json", load(f"{PKG}/daw_ui/layout.json"), "daw_ui/layout.json")

    print("== control_map (project authoring form; bundle form is derived at export) ==")
    cm = load(f"{PKG}/control_map.json")
    assert_(set(cm) == {"schema_version","params","pads"}
            and all(set(p) == {"id","cc","channel","assigned_by"} for p in cm["params"]),
            "control_map.json matches authored ControlMap {params[id,cc,channel,assigned_by], pads}")
    derived = {"schema_version":"2.0.0","pads":[],"arrays":[],
               "continuous":[{"parameter":p["id"],"mode":"cc14","cc_msb":i,"cc_lsb":i+32} for i,p in enumerate(cm["params"])]}
    check("control_map.schema.json", derived, "control_map.json DERIVED bundle form")

    print("== schema-less files (PROJECT_FILE_FORMAT.md §5 prose) ==")
    pj = load(f"{PKG}/project.json")
    assert_(pj.get("project_schema_version") == "2.0.0"
            and set(pj.get("identity",{})) == {"bundle_id","bundle_version"}
            and set(pj.get("engine_provenance",{})) == {"source","abi_version","parameters_sha256","imported_at"}
            and set(pj.get("editor_state",{})) == {"active_workspace","viewport_preview","theme","last_selection"},
            "project.json exact §5 field set")
    rp = load(f"{PKG}/repeaters.json")
    assert_(set(rp) == {"schema_version","repeaters"}, "repeaters.json {schema_version, repeaters}")
    pm = load(f"{PKG}/engine/parameters.json")
    params = [p["id"] for p in pm["parameters"]]
    assert_(pm.get("schema_version") == "2.0.0" and len(params) == 12, "engine/parameters.json (12 params)")

    print("== cross-reference coherence ==")
    def bound(layout):
        s = set()
        for el in layout["elements"]:
            if el.get("parameter"): s.add(el["parameter"])
            if el["type"] == "xy_pad":
                for ax in ("x_axis","y_axis"):
                    if el[ax].get("parameter"): s.add(el[ax]["parameter"])
        return s
    for w in ("phone_ui","daw_ui"):
        miss = set(params) - bound(load(f"{PKG}/{w}/layout.json"))
        assert_(not miss, f"{w}: all 12 params bound" + (f" (missing {sorted(miss)})" if miss else ""))
    assert_(not set(params) - {p["id"] for p in cm["params"]}, "control_map covers all 12 params")
    buses = {c["id"] for c in load(f"{PKG}/bus.json")["channels"]}
    daw = load(f"{PKG}/daw_ui/layout.json"); vis = load(f"{PKG}/visualizer/vis_config.json")
    vr_ok = True
    for rid, region in vis["regions"].items():
        el = next((e for e in daw["elements"] if e["id"] == rid), None)
        vr_ok &= bool(el) and el["type"] == "visualizer_region" and el["model"] == region["model"]
        vr_ok &= os.path.exists(f"{PKG}/visualizer/{region['model']}")
        for b in region["bindings"]:
            if b.get("channel"): vr_ok &= b["channel"] in buses
    assert_(vr_ok, "vis_config region↔daw element, model file present, channel in bus")
    assert_(all(e.get("channel") in buses for w in ("phone_ui","daw_ui")
                for e in load(f"{PKG}/{w}/layout.json")["elements"] if e["type"] == "meter"),
            "all meters reference a bus channel")
    h = hashlib.sha256(open(f"{PKG}/engine/parameters.json","rb").read()).hexdigest()
    assert_(h == pj["engine_provenance"]["parameters_sha256"], "provenance parameters_sha256 matches")
    sm = load(f"{PKG}/instrument/sample_map.json")
    assert_(all(os.path.exists(f"{PKG}/instrument/{z['sample']}") for z in sm["zones"]),
            "default sample_map backed by existing audio")


if __name__ == "__main__":
    self_test()
    validate_package()
    print("\nRESULT:", "ALL CONFORMANT ✅" if FAIL["n"] == 0 else f"{FAIL['n']} FAILURE(S) ❌")
    sys.exit(0 if FAIL["n"] == 0 else 1)
