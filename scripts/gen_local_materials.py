#!/usr/bin/env python3
"""Generate include/bundled_local_materials.h from data/local_materials.json.

Brands Creality does not catalogue (Hatchbox, ...) are compiled into the firmware and appended to the material
DB on every load (include/local_materials.h). They are not a LittleFS file because uploadfs wipes config.json.
Each entry has its own base.id (device-side lookups) and a base.tagId: the main-DB id written to the tag.
Re-run after editing data/local_materials.json:

    python3 scripts/gen_local_materials.py
"""
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / "data" / "local_materials.json"
MAIN = ROOT / "data" / "material_database.json"
OUT = ROOT / "include" / "bundled_local_materials.h"


def main() -> int:
    local = json.loads(SRC.read_text(encoding="utf-8"))
    main_ids = {e["base"].get("id", "") for e in json.loads(MAIN.read_text(encoding="utf-8"))["result"]["list"]}
    entries = local["result"]["list"]
    seen = set()
    for e in entries:
        base = e.get("base", {})
        pid, tag = base.get("id", ""), base.get("tagId", "")
        label = f"{pid or '?'} ({base.get('brand', '')} {base.get('name', '')})"
        if not pid or pid in main_ids or pid in seen:
            print(f"error: {label}: id is empty, duplicated, or already a main-DB id", file=sys.stderr)
            return 1
        if len(tag) != 5 or tag not in main_ids:
            print(f"error: {label}: tagId {tag!r} must be a 5-char id from {MAIN.name}", file=sys.stderr)
            return 1
        seen.add(pid)
    body = json.dumps(local, separators=(",", ":"), ensure_ascii=False)
    OUT.write_text(
        "#pragma once\n"
        "// Generated from data/local_materials.json; do not edit.\n"
        "// Re-run: python3 scripts/gen_local_materials.py\n"
        f'constexpr const char* BUNDLED_LOCAL_MATERIALS = R"json({body})json";\n',
        encoding="utf-8",
    )
    print(f"{len(entries)} local material(s) -> {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
