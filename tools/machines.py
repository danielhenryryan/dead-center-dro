#!/usr/bin/env python3
"""Machine profiles: check them and build them into Dead Center.

Each machine is one file in machines/, laid out as machines/machine.schema.json
describes. This tool is the only thing that reads those files:

    tools/machines.py list            what machines there are
    tools/machines.py check           check every profile and say what is wrong
    tools/machines.py build           check, then write core/src/dc_machines_data.c
    tools/machines.py build --check   fail if that file is out of date (used by CI)
    tools/machines.py new my-lathe    start a new profile from an example

Needs only Python 3.8 or later. docs/MACHINES.md is the guide.
"""
import argparse
import json
import re
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MACHINES_DIR = ROOT / "machines"
SCHEMA_PATH = MACHINES_DIR / "machine.schema.json"
DATA_PATH = ROOT / "core" / "src" / "dc_machines_data.c"

MAX_FILE_BYTES = 64 * 1024
MAX_GEARS = 200          # the chart position is kept in one byte
MARK_GRID = 42
# Pulses closer than 1 ms are treated as electrical noise (dc_tach.c), so at
# top speed the magnets must pass at least 1.5 ms apart.
MAX_RPM_TIMES_MAGNETS = 40000
RANGE_SLOTS = 4          # DC_RANGES_MAX
MARK_SLOTS = 4           # DC_MARK_RECTS_MAX
CONTROL_SLOTS = 3        # DC_CHART_CONTROLS_MAX
KINDS = {"lathe": "DC_KIND_LATHE", "mill": "DC_KIND_MILL",
         "drill-press": "DC_KIND_DRILL_PRESS", "other": "DC_KIND_OTHER"}
UNFINISHED = "FILL IN"   # a source that still says this has not been written


class Fault(Exception):
    """Something wrong with a profile, worded for the person fixing it."""


# ---- reading -------------------------------------------------------------

def _no_duplicates(pairs):
    seen = {}
    for key, value in pairs:
        if key in seen:
            raise Fault('"%s" appears twice in the same block' % key)
        seen[key] = value
    return seen


def _no_fractions(text):
    raise Fault("%s is not a whole number; every number in a profile is a whole number "
                "(chart values go in quotes, as printed)" % text)


def read_json(path):
    raw = path.read_bytes()
    if len(raw) > MAX_FILE_BYTES:
        raise Fault("the file is larger than %d KB" % (MAX_FILE_BYTES // 1024))
    try:
        text = raw.decode("ascii")
    except UnicodeDecodeError:
        raise Fault("the file has a character outside plain ASCII; use plain letters, "
                    "digits and punctuation only")
    try:
        return json.loads(text, object_pairs_hook=_no_duplicates,
                          parse_float=_no_fractions, parse_constant=_no_fractions)
    except json.JSONDecodeError as e:
        raise Fault("not valid JSON at line %d, column %d: %s" % (e.lineno, e.colno, e.msg))


# ---- the schema ----------------------------------------------------------
# A small reader for the parts of JSON Schema that machine.schema.json uses,
# so the schema file is the one place the layout is written down.

_NOTES = {"$schema", "title", "description", "$defs"}
_RULES = {"type", "const", "enum", "pattern", "minLength", "maxLength", "minimum", "maximum",
          "multipleOf", "minItems", "maxItems", "items", "properties", "required",
          "additionalProperties", "$ref"}


def _is_type(value, name):
    if name == "object":
        return isinstance(value, dict)
    if name == "array":
        return isinstance(value, list)
    if name == "string":
        return isinstance(value, str)
    if name == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if name == "boolean":
        return isinstance(value, bool)
    if name == "null":
        return value is None
    raise ValueError("schema uses a type this tool does not know: %s" % name)


def _show(value):
    return json.dumps(value)


def schema_faults(value, rule, root, where, hint=None):
    """Every way `value` breaks `rule`, as (where, message) pairs. `hint` is the
    schema's own description of the field, used to say what is wanted."""
    hint = rule.get("description", hint)
    unknown = set(rule) - _NOTES - _RULES
    if unknown:
        raise ValueError("schema uses keywords this tool does not know: %s" % sorted(unknown))
    out = []
    if "$ref" in rule:
        ref = rule["$ref"]
        if not ref.startswith("#/$defs/"):
            raise ValueError("schema reference this tool does not know: %s" % ref)
        out += schema_faults(value, root["$defs"][ref[len("#/$defs/"):]], root, where, hint)
    if "type" in rule:
        names = rule["type"] if isinstance(rule["type"], list) else [rule["type"]]
        if not any(_is_type(value, n) for n in names):
            out.append((where, "must be %s, not %s" % (" or ".join(names), _show(value))))
            return out
    if "const" in rule and value != rule["const"]:
        out.append((where, "must be %s" % _show(rule["const"])))
    if "enum" in rule and value not in rule["enum"]:
        out.append((where, "must be one of %s, not %s"
                    % (", ".join(_show(v) for v in rule["enum"]), _show(value))))
    if isinstance(value, str):
        if len(value) < rule.get("minLength", 0):
            out.append((where, "is too short (at least %d characters)" % rule["minLength"]))
        if "maxLength" in rule and len(value) > rule["maxLength"]:
            out.append((where, "%s is too long: %d characters, and %d is the most that fits"
                        % (_show(value), len(value), rule["maxLength"])))
        if "pattern" in rule and not re.search(rule["pattern"], value):
            out.append((where, "%s is not allowed here. %s"
                        % (_show(value), hint or "It must match %s" % rule["pattern"])))
    if isinstance(value, int) and not isinstance(value, bool):
        if "minimum" in rule and value < rule["minimum"]:
            out.append((where, "%d is below the least allowed, %d" % (value, rule["minimum"])))
        if "maximum" in rule and value > rule["maximum"]:
            out.append((where, "%d is above the most allowed, %d" % (value, rule["maximum"])))
        if "multipleOf" in rule and value % rule["multipleOf"]:
            out.append((where, "%d must be a multiple of %d" % (value, rule["multipleOf"])))
    if isinstance(value, list):
        if len(value) < rule.get("minItems", 0):
            out.append((where, "needs at least %d entries, and has %d" % (rule["minItems"], len(value))))
        if "maxItems" in rule and len(value) > rule["maxItems"]:
            out.append((where, "has %d entries, and %d is the most allowed" % (len(value), rule["maxItems"])))
        if "items" in rule:
            for i, item in enumerate(value):
                out += schema_faults(item, rule["items"], root, "%s[%d]" % (where, i))
    if isinstance(value, dict):
        props = rule.get("properties", {})
        for name in rule.get("required", []):
            if name not in value:
                out.append((where, 'is missing "%s"' % name))
        for name, item in value.items():
            inner = "%s.%s" % (where, name) if where else name
            if name in props:
                out += schema_faults(item, props[name], root, inner)
            elif rule.get("additionalProperties") is False:
                out.append((inner, "is not something a profile has (check the spelling)"))
    return out


# ---- checks the schema cannot express --------------------------------------

def range_for(ranges, rpm):
    """The same choice the firmware makes (dc_range_for)."""
    for i, r in enumerate(ranges):
        if not r["min_rpm"] <= rpm <= r["max_rpm"]:
            continue
        near_top = rpm * 10 > r["max_rpm"] * 9
        nxt = ranges[i + 1] if i + 1 < len(ranges) else None
        if near_top and nxt and nxt["min_rpm"] <= rpm <= nxt["max_rpm"]:
            continue
        return i
    return -1


def flatten_chart(chart):
    """The chart as a plain list of settings, coarsest first, blanks left out."""
    last = chart["controls"][-1]["positions"]
    gears = []
    for row in chart["rows"]:
        for position, tpi, feed in zip(last, row["tpi"], row["feed"]):
            if tpi is not None and feed is not None:
                gears.append({"at": list(row["at"]) + [position], "tpi": tpi, "feed": feed})
    return gears


def _source_faults(block, where):
    if block["source"].upper().startswith(UNFINISHED):
        yield (where + ".source", "still says %s: write where these numbers came from" % UNFINISHED)


def meaning_faults(m, stem):
    """Faults in a profile that already has the right layout."""
    out = []
    if m["id"] != stem:
        out.append(("id", 'is "%s" but the file is named %s.json; they must match' % (m["id"], stem)))

    speeds = m["speeds"]
    out += _source_faults(speeds, "speeds")
    ranges = speeds["ranges"]
    names = [r["name"] for r in ranges]
    for i, r in enumerate(ranges):
        where = "speeds.ranges[%d]" % i
        if r["min_rpm"] >= r["max_rpm"]:
            out.append((where, "min_rpm must be below max_rpm"))
        if names.count(r["name"]) > 1:
            out.append((where + ".name", '"%s" is used by more than one range' % r["name"]))
        if i and (r["min_rpm"] < ranges[i - 1]["min_rpm"] or r["max_rpm"] < ranges[i - 1]["max_rpm"]):
            out.append((where, "ranges must be listed slowest first"))
        for k, rect in enumerate(r.get("mark", [])):
            inner = "%s.mark[%d]" % (where, k)
            if rect["x"] + rect["w"] > MARK_GRID or rect["y"] + rect["h"] > MARK_GRID:
                out.append((inner, "runs off the %d by %d grid" % (MARK_GRID, MARK_GRID)))
            if rect["line"] and rect["line"] * 2 >= min(rect["w"], rect["h"]):
                out.append((inner, "the outline is too thick for a rectangle this small; "
                                   "use line 0 to fill it"))
    top = max(r["max_rpm"] for r in ranges)
    if top * m["pickup"]["magnets"] > MAX_RPM_TIMES_MAGNETS:
        out.append(("pickup.magnets", "%d magnets at %d RPM pass faster than the pickup can be read "
                                      "reliably; use fewer magnets" % (m["pickup"]["magnets"], top)))
    start = speeds["start_target_rpm"]
    if not out and range_for(ranges, start) < 0:
        out.append(("speeds.start_target_rpm", "%d RPM is not inside any range" % start))

    chart = m.get("chart")
    if chart:
        out += _source_faults(chart, "chart")
        controls = chart["controls"]
        for i, c in enumerate(controls):
            if len(set(c["positions"])) != len(c["positions"]):
                out.append(("chart.controls[%d].positions" % i, "lists the same position twice"))
        last = controls[-1]["positions"]
        seen_rows = set()
        sound = True
        for i, row in enumerate(chart["rows"]):
            where = "chart.rows[%d]" % i
            if len(row["at"]) != len(controls) - 1:
                out.append((where + ".at", "needs one position for each control except the last "
                                           "(%d), and has %d" % (len(controls) - 1, len(row["at"]))))
                sound = False
                continue
            for k, position in enumerate(row["at"]):
                if position not in controls[k]["positions"]:
                    out.append((where + ".at", '"%s" is not a position of %s'
                                % (position, controls[k]["name"])))
            if tuple(row["at"]) in seen_rows:
                out.append((where + ".at", "this row is listed twice"))
            seen_rows.add(tuple(row["at"]))
            for column in ("tpi", "feed"):
                if len(row[column]) != len(last):
                    out.append(("%s.%s" % (where, column),
                                "needs one value for each position of %s (%d), and has %d; "
                                "use null for a blank cell"
                                % (controls[-1]["name"], len(last), len(row[column]))))
                    sound = False
            if sound:
                for k, (tpi, feed) in enumerate(zip(row["tpi"], row["feed"])):
                    if (tpi is None) != (feed is None):
                        out.append((where, "position %s has a thread but no feed, or a feed but no "
                                           "thread; give both or make both null" % last[k]))
        if sound:
            gears = flatten_chart(chart)
            if not gears:
                out.append(("chart.rows", "every cell is blank"))
            if len(gears) > MAX_GEARS:
                out.append(("chart.rows", "has %d settings, and %d is the most allowed"
                            % (len(gears), MAX_GEARS)))
            if chart["start_at"] not in [g["at"] for g in gears]:
                out.append(("chart.start_at", "%s is not a setting on this chart"
                            % "-".join(chart["start_at"])))
    return out


def load_schema():
    return json.loads(SCHEMA_PATH.read_text(encoding="ascii"))


def check_profile(m, stem, schema):
    """All faults in one profile, as (where, message) pairs."""
    faults = schema_faults(m, schema, schema, "")
    return faults if faults else meaning_faults(m, stem)


def machine_key(machine_id):
    return zlib.crc32(machine_id.encode("ascii")) & 0xFFFFFFFF


def load_all(folder=MACHINES_DIR):
    """Every profile in the folder, sorted by id. Raises Fault listing all problems."""
    schema = load_schema()
    machines, problems = [], []
    for path in sorted(folder.glob("*.json")):
        if path.name == SCHEMA_PATH.name:
            continue
        try:
            m = read_json(path)
        except Fault as e:
            problems.append("%s: %s" % (path.name, e))
            continue
        faults = check_profile(m, path.stem, schema)
        problems += ["%s: %s %s" % (path.name, where, text) if where else "%s: %s" % (path.name, text)
                     for where, text in faults]
        if not faults:
            machines.append(m)
    keys = {}
    for m in machines:
        other = keys.setdefault(machine_key(m["id"]), m["id"])
        if other != m["id"]:
            problems.append('%s.json: its id clashes with "%s"; pick a slightly different id'
                            % (m["id"], other))
    if not machines and not problems:
        problems.append("there are no machine profiles in %s" % folder)
    if problems:
        raise Fault("\n".join(problems))
    return machines


# ---- writing the C table -----------------------------------------------------

def c_string(text):
    if text is None:
        return "NULL"
    out = []
    for ch in text:
        if ch in '\\"':
            out.append("\\" + ch)
        elif ch == "?":
            out.append("\\?")  # no trigraphs
        else:
            out.append(ch)
    return '"%s"' % "".join(out)


def _slots(items, count, blank):
    return list(items) + [blank] * (count - len(items))


def _range_c(r):
    rects = _slots(["{ %d, %d, %d, %d, %d }" % (q["x"], q["y"], q["w"], q["h"], q["line"])
                    for q in r.get("mark", [])], MARK_SLOTS, "{ 0, 0, 0, 0, 0 }")
    return "{ %s, %d, %d, %d, { %s } }" % (c_string(r["name"]), r["min_rpm"], r["max_rpm"],
                                          len(r.get("mark", [])), ", ".join(rects))


def render(machines):
    """The whole of dc_machines_data.c."""
    lines = [
        "/* GENERATED FILE. Do not edit.",
        " *",
        " * Written by tools/machines.py from the machine profiles in machines/.",
        " * To change a machine, edit its file there and run: tools/machines.py build",
        " */",
        '#include "dc/dc_machine.h"',
        "",
        "#include <stddef.h>",
        "",
    ]
    for m in machines:
        chart = m.get("chart")
        if not chart:
            continue
        gears = flatten_chart(chart)
        lines.append("static const dc_gear_t %s_gears[%d] = {" % (m["id"].replace("-", "_"), len(gears)))
        for g in gears:
            at = _slots([c_string(p) for p in g["at"]], CONTROL_SLOTS, "NULL")
            lines.append("    { { %s }, %s, %s }," % (", ".join(at), c_string(g["tpi"]), c_string(g["feed"])))
        lines += ["};", ""]

    lines.append("const dc_machine_t dc_machine_table[] = {")
    for m in machines:
        speeds = m["speeds"]
        ranges = speeds["ranges"]
        chart = m.get("chart")
        blank_range = "{ NULL, 0, 0, 0, { %s } }" % ", ".join(["{ 0, 0, 0, 0, 0 }"] * MARK_SLOTS)
        lines += [
            "    {",
            "        .id = %s," % c_string(m["id"]),
            "        .name = %s," % c_string(m["name"]),
            "        .title = %s," % c_string(m["name"].upper()),
            "        .key = 0x%08Xu," % machine_key(m["id"]),
            "        .kind = %s," % KINDS[m["kind"]],
            "        .example = %s," % ("true" if m.get("example") else "false"),
            "        .word_machine = %s," % c_string(m["words"]["machine"]),
            "        .word_hand_turn = %s," % c_string(m["words"]["hand_turn"]),
            "        .word_work = %s," % c_string(m["words"]["work"]),
            "        .pickup_magnets = %d," % m["pickup"]["magnets"],
            "        .min_rpm = %d," % min(r["min_rpm"] for r in ranges),
            "        .max_rpm = %d," % max(r["max_rpm"] for r in ranges),
            "        .start_target_rpm = %d," % speeds["start_target_rpm"],
            "        .selector = %s," % c_string(speeds["selector"]),
            "        .range_count = %d," % len(ranges),
            "        .range = {",
        ]
        lines += ["            %s," % text for text in _slots([_range_c(r) for r in ranges], RANGE_SLOTS, blank_range)]
        lines.append("        },")
        if chart:
            gears = flatten_chart(chart)
            cross = chart.get("cross_feed")
            names = _slots([c_string(c["name"]) for c in chart["controls"]], CONTROL_SLOTS, "NULL")
            lines += [
                "        .chart = {",
                "            .control_count = %d," % len(chart["controls"]),
                "            .control = { %s }," % ", ".join(names),
                "            .gear_count = %d," % len(gears),
                "            .gear = %s_gears," % m["id"].replace("-", "_"),
                "            .start = %d," % [g["at"] for g in gears].index(chart["start_at"]),
                "            .cross_num = %d," % (cross["ratio"][0] if cross else 0),
                "            .cross_den = %d," % (cross["ratio"][1] if cross else 0),
                "            .cross_label = %s," % c_string(cross["label"] if cross else None),
                "            .note = %s," % c_string(chart.get("note")),
                "            .thread_note = %s," % c_string(chart.get("thread_note")),
                "        },",
            ]
        else:
            lines += [
                "        .chart = {",
                "            .control_count = 0,",
                "            .control = { %s }," % ", ".join(["NULL"] * CONTROL_SLOTS),
                "            .gear_count = 0,",
                "            .gear = NULL,",
                "            .start = 0,",
                "            .cross_num = 0,",
                "            .cross_den = 0,",
                "            .cross_label = NULL,",
                "            .note = NULL,",
                "            .thread_note = NULL,",
                "        },",
            ]
        lines.append("    },")
    lines += ["};", "", "const unsigned dc_machine_table_count = %d;" % len(machines), ""]
    return "\n".join(lines)


# ---- commands --------------------------------------------------------------

def cmd_check(_args):
    machines = load_all()
    print("%d machine profile%s checked, no faults." % (len(machines), "" if len(machines) == 1 else "s"))


def cmd_list(_args):
    for m in load_all():
        chart = m.get("chart")
        ranges = m["speeds"]["ranges"]
        print("%-18s %s%s" % (m["id"], m["name"], "  (made-up example)" if m.get("example") else ""))
        print("    %s, %d to %d RPM in %d range%s: %s"
              % (m["kind"], min(r["min_rpm"] for r in ranges), max(r["max_rpm"] for r in ranges),
                 len(ranges), "" if len(ranges) == 1 else "s", ", ".join(r["name"] for r in ranges)))
        print("    speeds %s" % ("checked at the machine" if m["speeds"]["checked_at_machine"]
                                 else "not checked at the machine"))
        if chart:
            print("    feed and thread chart: %d settings, %s"
                  % (len(flatten_chart(chart)), "checked at the machine" if chart["checked_at_machine"]
                     else "not checked at the machine"))
        else:
            print("    no feed and thread chart")


def cmd_build(args):
    text = render(load_all())
    current = DATA_PATH.read_text(encoding="ascii") if DATA_PATH.exists() else ""
    if args.check:
        if text != current:
            raise Fault("%s does not match the profiles in machines/.\n"
                        "Run tools/machines.py build and commit the result."
                        % DATA_PATH.relative_to(ROOT))
        print("%s matches the machine profiles." % DATA_PATH.relative_to(ROOT))
        return
    if text == current:
        print("%s is already up to date." % DATA_PATH.relative_to(ROOT))
        return
    DATA_PATH.write_text(text, encoding="ascii")
    print("Wrote %s." % DATA_PATH.relative_to(ROOT))


def cmd_new(args):
    schema = load_schema()
    id_rule = schema["properties"]["id"]
    faults = schema_faults(args.id, id_rule, schema, "id")
    if faults:
        raise Fault("\n".join("%s %s" % f for f in faults))
    target = MACHINES_DIR / (args.id + ".json")
    if target.exists():
        raise Fault("%s already exists" % target.relative_to(ROOT))
    like = MACHINES_DIR / (args.like + ".json")
    if not like.exists():
        raise Fault("there is no machine called %s to start from" % args.like)
    m = read_json(like)
    m["id"] = args.id
    m.pop("example", None)
    m["speeds"]["source"] = UNFINISHED + ": the manual and section, or the plate, these speeds came from."
    m["speeds"]["checked_at_machine"] = False
    if "chart" in m:
        m["chart"]["source"] = UNFINISHED + ": the plate or manual page this chart was copied from."
        m["chart"]["checked_at_machine"] = False
    target.write_text(json.dumps(m, indent=2) + "\n", encoding="ascii")
    print("Wrote %s as a copy of %s." % (target.relative_to(ROOT), args.like))
    print("Replace every value with your machine's, then run: tools/machines.py check")
    print("It will not pass until both sources say where the numbers came from.")


def main(argv=None):
    parser = argparse.ArgumentParser(description="Check machine profiles and build them into Dead Center.")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("list", help="say what machines there are").set_defaults(run=cmd_list)
    sub.add_parser("check", help="check every profile").set_defaults(run=cmd_check)
    build = sub.add_parser("build", help="check, then write core/src/dc_machines_data.c")
    build.add_argument("--check", action="store_true", help="only say whether that file is up to date")
    build.set_defaults(run=cmd_build)
    new = sub.add_parser("new", help="start a new profile from an existing one")
    new.add_argument("id", help="short name: lower-case letters, digits and hyphens")
    new.add_argument("--like", default="example-lathe", help="the profile to copy (default: example-lathe)")
    new.set_defaults(run=cmd_new)
    args = parser.parse_args(argv)
    try:
        args.run(args)
    except Fault as e:
        print(str(e), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
