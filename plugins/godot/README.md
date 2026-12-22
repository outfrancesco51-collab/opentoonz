# OpenToonz for Godot 4 (initial plugin)

Use OpenToonz xsheet **timing data** inside Godot 4: play it back, seek,
and react per frame from GDScript or from a small native GDExtension.

## Honest status

What is real today:

- **GDScript addon** (`addons/opentoonz/`): an `EditorPlugin` registering
  two node types.
  - `OpenToonzPlayer` (Node2D): loads xsheet JSON schema v1, plays /
    pauses / seeks at the exported fps, emits `frame_changed(frame)`,
    exposes `active_cells()`, and draws a schematic strip of the cells
    active at the current frame (one row per column).
  - `OpenToonzCanvas` (Node2D): **stub**. Draws a checkerboard + border
    only; `is_stub()` returns `true`. No brush engine, no drawing.
- **Sample data** (`sample/sample_xsheet.json`): valid schema v1 file.
- **GDExtension sources** (`gdextension/`): minimal godot-cpp classes
  `OpenToonzPlayerNative` (fps / frame_count / current_frame / loop
  properties, play/pause/stop/seek, `frame_changed` signal) and
  `OpenToonzCanvasNative` (checkerboard stub), with CMake build against
  godot-cpp 4.2. The native player does **not** parse JSON yet.

What does **not** exist yet (do not assume otherwise):

- No OpenToonz exporter producing schema v1 JSON (the schema below is
  the contract a future exporter must implement).
- No rendering of OpenToonz drawings/levels, no SpriteFrames /
  AnimationPlayer / Skeleton2D conversion.
- No drawing inside Godot, no link to tnzcore or any OpenToonz library.
- The GDExtension is **not** part of the main OpenToonz CMake build.

## Install the GDScript addon

1. Copy `addons/opentoonz/` into your Godot 4 project as
   `res://addons/opentoonz/`.
2. In Godot: *Project → Project Settings → Plugins* → enable **OpenToonz**.
3. Add an `OpenToonzPlayer` node, set `xsheet_path` to a schema v1 JSON
   file (try `sample/sample_xsheet.json`), call `play()`.

```gdscript
extends Node2D

@onready var player: OpenToonzPlayer = $OpenToonzPlayer

func _ready() -> void:
	player.frame_changed.connect(_on_frame_changed)
	player.load_xsheet("res://sample_xsheet.json")
	player.play()

func _on_frame_changed(frame: int) -> void:
	for cell in player.active_cells(frame):
		print(frame, " ", cell.column, " -> ", cell.label)
```

## JSON xsheet schema v1 (exporter contract)

This schema is the stable contract between a future OpenToonz exporter
and this plugin. Frames are **0-based**; a cell covers
`start .. start + length - 1`. Gaps (frames with no cell in a column)
are allowed and mean "nothing shown".

```json
{
  "schemaVersion": 1,
  "fps": 24,
  "frameCount": 48,
  "columns": [
    {
      "name": "A",
      "type": "level",
      "cells": [
        { "start": 0,  "length": 12, "label": "a_001" },
        { "start": 12, "length": 12, "label": "a_002" }
      ]
    },
    {
      "name": "Camera",
      "type": "camera",
      "cells": [ { "start": 0, "length": 48, "label": "cam_static" } ]
    }
  ]
}
```

| Field | Type | Meaning |
|---|---|---|
| `schemaVersion` | int | Must be `1` for this plugin version |
| `fps` | number > 0 | Playback rate of the xsheet |
| `frameCount` | int > 0 | Total frames; valid frames `0 .. frameCount-1` |
| `columns[].name` | string | Column name as in the xsheet |
| `columns[].type` | string | e.g. `level`, `camera` (free-form for now) |
| `columns[].cells[].start` | int ≥ 0 | First frame of the cell (0-based) |
| `columns[].cells[].length` | int > 0 | Frames the cell is held |
| `columns[].cells[].label` | string | Drawing/level frame label |

Exporter rules for the future implementation: emit cells sorted by
`start`, non-overlapping within a column, `start + length <= frameCount`.
The player tolerates gaps and unknown extra fields.

## Build the GDExtension (optional, native classes)

Requires CMake ≥ 3.16, a C++17 compiler and internet access for the
first godot-cpp fetch (or set `GODOT_CPP_DIR` / place a godot-cpp 4.2
checkout at `gdextension/godot-cpp/`).

```sh
cd gdextension
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The library is written to `../bin/` with the name expected by
`opentoonz.gdextension`. To use it in a project, copy into
`res://addons/opentoonz/`: the `bin/` folder and
`gdextension/opentoonz.gdextension`, alongside the GDScript addon files.
Godot then registers `OpenToonzPlayerNative` and
`OpenToonzCanvasNative` as node types. Only x86_64 desktop
debug/release entries are declared; add more in `opentoonz.gdextension`
when building other platforms/architectures.

## Layout

```
plugins/godot/
├── README.md                  this file
├── addons/opentoonz/          GDScript addon (EditorPlugin + nodes)
│   ├── plugin.cfg
│   ├── plugin.gd
│   ├── opentoonz_player.gd    schema v1 playback (real)
│   └── opentoonz_canvas.gd    checkerboard stub
├── sample/sample_xsheet.json  valid schema v1 example
└── gdextension/               native classes (standalone CMake)
    ├── opentoonz.gdextension
    ├── CMakeLists.txt
    └── src/                   register_types, player, canvas
```
