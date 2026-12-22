#!/usr/bin/env python3
"""Export an OpenToonz scene (.tnz) xsheet to Godot JSON schema v1.

Reads the XML persisted by TXsheet/TXshLevelColumn (see
toonz/sources/toonzlib/txsheet.cpp and txshlevelcolumn.cpp):

  <xsheet><columns><levelColumn><cells>
    <cell>ROW COUNT <level>...</level> FID INCREMENT</cell>
  ...

Each <cell> run is expanded into grouped exposures: consecutive rows with
the same level and frame id collapse into one {start, length, label} entry,
matching plugins/godot/README.md schema v1. Sound/mesh/palette columns are
exported with their type and no cells (timing only for level columns);
this is a timing exporter, it does not render drawings.

Usage: godot_export.py scene.tnz [-o out.json] [--fps N]
"""
import argparse
import json
import re
import sys
import xml.etree.ElementTree as ET

COLUMN_TYPES = {
    "levelColumn": "level",
    "soundColumn": "sound",
    "soundTextColumn": "sound",
    "meshColumn": "mesh",
    "paletteColumn": "palette",
    "zeraryFxColumn": "fx",
}


def _level_label(cell):
    """Best-effort level name from a persisted <cell> element."""
    for el in cell.iter():
        for key in ("name", "path"):
            if el.get(key):
                return el.get(key).replace("\\", "/").rsplit("/", 1)[-1]
    text = " ".join("".join(cell.itertext()).split())
    m = re.search(r"([A-Za-z0-9_.\-]+\.(?:pli|tlv|tzu|png|tif|tga))", text)
    return m.group(1) if m else "level"


def _cell_run(cell):
    """Return (row, count, fid, increment) from <cell> text nodes.

    Persisted form: row count <level/> fid increment, where the level is a
    child element, so leading text holds 'row count' and the tail of the
    last child holds 'fid increment'.
    """
    head = (cell.text or "").split()
    if len(head) < 2:
        return None
    row, count = int(head[0]), int(head[1])
    tail = ""
    for child in cell:
        if child.tail and child.tail.split():
            tail = child.tail
    parts = tail.split()
    fid = parts[0] if parts else "1"
    increment = int(parts[1]) if len(parts) > 1 else 0
    return row, count, fid, increment


def export_scene(path, fps_override=None):
    tree = ET.parse(path)
    root = tree.getroot()

    fps = fps_override
    if fps is None:
        fps_el = root.find(".//fps")
        fps = float(fps_el.text) if fps_el is not None and fps_el.text else 24.0

    columns = []
    frame_count = 0
    columns_el = root.find(".//xsheet/columns")
    if columns_el is None:
        columns_el = root.find(".//columns")
    if columns_el is None:
        raise ValueError("no <xsheet><columns> found: not an OpenToonz scene?")

    for idx, col in enumerate(list(columns_el)):
        ctype = COLUMN_TYPES.get(col.tag, col.tag)
        cells = []
        if col.tag == "levelColumn":
            for cell in col.findall("./cells/cell"):
                run = _cell_run(cell)
                if run is None:
                    continue
                row, count, fid, increment = run
                label = _level_label(cell)
                if increment == 0:
                    cells.append(
                        {"start": row, "length": count,
                         "label": f"{label}_{fid}"})
                else:
                    for i in range(count):
                        cells.append(
                            {"start": row + i, "length": 1,
                             "label": f"{label}_{int(fid) + i * increment}"})
                frame_count = max(frame_count, row + count)
            # merge adjacent identical labels
            merged = []
            for c in sorted(cells, key=lambda c: c["start"]):
                if (merged and merged[-1]["label"] == c["label"]
                        and merged[-1]["start"] + merged[-1]["length"] == c["start"]):
                    merged[-1]["length"] += c["length"]
                else:
                    merged.append(dict(c))
            cells = merged
        columns.append({"name": f"Col{idx + 1}", "type": ctype, "cells": cells})

    if frame_count == 0:
        frame_count = 1
    return {"schemaVersion": 1, "fps": fps, "frameCount": frame_count,
            "columns": columns}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("scene", help="OpenToonz .tnz scene file")
    ap.add_argument("-o", "--output", help="output JSON (default: stdout)")
    ap.add_argument("--fps", type=float, help="override scene fps")
    args = ap.parse_args(argv)
    try:
        data = export_scene(args.scene, args.fps)
    except (ET.ParseError, ValueError, OSError) as exc:
        print(f"godot_export: {exc}", file=sys.stderr)
        return 1
    text = json.dumps(data, indent=2, sort_keys=True)
    if args.output:
        with open(args.output, "w", encoding="utf-8") as fh:
            fh.write(text + "\n")
    else:
        print(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
