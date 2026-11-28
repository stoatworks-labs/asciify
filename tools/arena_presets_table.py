#!/usr/bin/env python3
"""
presets/arena.json from source/Presets.h, so Resolume's own preset menu and the
plugin's Preset control cannot disagree.

    tools/arena_presets_table.py           rewrite presets/arena.json
    tools/arena_presets_table.py --check   exit 1 if it is stale (tools/verify.sh)

Each row of Presets.h becomes an Arena preset that sets every control the row
covers AND the plugin's own Preset choice to the row's name. Option controls are
written by option NAME, which comes from presets/arena-schema.json (harvested
from Arena by stoatworks-backend/resolume-presets/arena_presets.py). Ink and
Paper are colours, which Arena shows as three ranges each (Ink, Ink_Green,
Ink_Blue). Arena-only presets, which the plugin's table does not have, live in
presets/arena-extra.json and are appended as they are.

Mix is the wet/dry and stays the operator's (`keep`); the Custom Set string is
a text control, which Arena presets here do not touch.

After this, `arena_presets.py build <repo>` turns arena.json into the XML that
CMake compiles in.
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
DISPLAY = "SW Asciify"
UID = "AS01"

# The order of presets::Param, by the names Arena shows.
ORDER = ["Columns", "Characters", "Structure", "Tone", "Contrast", "Invert", "Dither", "Tint",
         "Ink", "Ink_Green", "Ink_Blue", "Paper", "Paper_Green", "Paper_Blue",
         "Paper Opacity", "Glyph Edge"]
KEEP = ["Mix"]


def build():
    src = (ROOT / "source/Presets.h").read_text()
    schema = json.loads((ROOT / "presets/arena-schema.json").read_text())[DISPLAY]["params"]
    by_name = {p["name"]: p for p in schema}
    enum = re.search(r"enum Param\s*\{(.*?)\};", src, re.S).group(1)
    names = re.findall(r"\bk[A-Z]\w*", enum)
    if len(names) != len(ORDER) + 1:  # + kParamCount
        sys.exit(f"presets::Param has {len(names) - 1} entries and ORDER {len(ORDER)}: update ORDER")
    table = re.search(r"kPresets\[\]\s*=\s*\{(.*)\};", src, re.S).group(1)
    table = re.sub(r"/\*.*?\*/", " ", table)      # the per-value labels
    table = re.sub(r"//[^\n]*", " ", table)
    presets = []
    for m in re.finditer(r'\{\s*"([^"]+)",\s*\{(.*?)\}\s*\}', table, re.S):
        name, body = m.group(1), m.group(2)
        vals = [float(x.rstrip("f")) for x in re.findall(r"-?\d+(?:\.\d+)?f?", body)]
        if len(vals) != len(ORDER):
            sys.exit(f"{name}: {len(vals)} values, expected {len(ORDER)}")
        params = {}
        for n, v in zip(ORDER, vals):
            p = by_name[n]
            if p["type"] == "choice":
                params[n] = p["options"][int(v)]
            elif p["type"] == "bool":
                params[n] = bool(v)
            else:
                params[n] = v
        params["Preset"] = name
        # Arena lists preset files without their commas.
        presets.append({"name": name.replace(",", ""), "params": params})
    rows = [p["params"]["Preset"] for p in presets]
    if rows != by_name["Preset"]["options"][1:]:
        sys.exit(f"Presets.h rows {rows} do not match the Preset choice Arena listed "
                 f"{by_name['Preset']['options'][1:]}: re-harvest the schema")
    extra = ROOT / "presets/arena-extra.json"
    if extra.exists():
        presets += json.loads(extra.read_text())
    out = {DISPLAY: {"kind": "effect", "uid": UID, "keep": KEEP, "presets": presets}}
    return json.dumps(out, indent=2) + "\n"


def main():
    want = build()
    path = ROOT / "presets/arena.json"
    if "--check" in sys.argv[1:]:
        if not path.exists() or path.read_text() != want:
            print("presets/arena.json is stale against source/Presets.h: run tools/arena_presets_table.py, "
                  "then arena_presets.py build")
            return 1
        print("   presets/arena.json agrees with source/Presets.h")
        return 0
    path.write_text(want)
    print(f"wrote {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
