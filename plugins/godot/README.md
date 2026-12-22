# OpenToonz for Godot 4 — GDExtension plugin

Play OpenToonz xsheet timing inside Godot 4.2+ with a **native
GDExtension**: `OpenToonzPlayer` node + `OpenToonzXsheet` resource,
parsing the JSON schema v1 produced by `tools/godot_export.py`
(`.tnz` → JSON) in native code.

## Honest status

Real today:

- **Native classes** (`gdextension/src/`, godot-cpp 4.2):
  - `OpenToonzXsheet` (Resource): `load_from_file(path)`,
    `load_from_json(text)`, `is_valid()`, read-only `fps` /
    `frame_count` / `column_count` / `source_path`,
    `get_column_names()`, `active_cells(frame)`.
  - `OpenToonzPlayer` (Node2D): inspector properties `xsheet`
    (OpenToonzXsheet), `xsheet_path` (`*.json`), `texture_base_path`,
    `loop`, `autoplay`, `playback_speed`, `cell_size`, `show_labels`,
    `show_strip`; read-only `fps` / `frame_count` / `current_frame` /
    `playing`. Methods `load_xsheet()`, `play()`, `pause()`, `stop()`,
    `seek(frame)`, `active_cells(frame = -1)`. Signals
    `frame_changed(frame)`, `finished`, `looped`,
    `xsheet_loaded(frame_count, column_count)`.
  - `OpenToonzCanvas` (Node2D): checkerboard placeholder, `is_stub()`
    returns `true`. No brush engine yet.
  - Native JSON schema v1 parser (`src/xsheet_data.cpp`, no Godot
    dependency, unit-tested in `gdextension/tests/`).
  - Drawing: per column, the active cell is drawn as its texture when
    the cell has a `texture`/`path` field, or when
    `texture_base_path/<label>.png` exists; otherwise an honest
    labeled placeholder layer + timing strip. OpenToonz vector levels
    are **not** rendered.
- **GDScript fallback** (`addons/opentoonz/*_player.gd`,
  `*_canvas.gd`, registered as `OpenToonzPlayerScript` /
  `OpenToonzCanvasScript`): same schema v1 playback without the
  native library.
- **Exporter**: `tools/godot_export.py scene.tnz -o scene.json`
  (timing only; see its docstring for limits).
- **Sample + example**: `sample/sample_xsheet.json`,
  `example/main.tscn` + `example/main.gd`.

Not yet: rendering `.pli`/`.tlv` levels, SpriteFrames/AnimationPlayer
conversion, drawing inside Godot, link to tnzcore, prebuilt binaries
in this repo (build them, below, or via the prepared CI workflow).

## Install in a Godot project

1. Build the native library (next section) — it lands in
   `addons/opentoonz/bin/`.
2. Copy `addons/opentoonz/` into your project as
   `res://addons/opentoonz/` (includes `opentoonz.gdextension`,
   `bin/`, GDScript fallback, `plugin.cfg`).
3. Restart Godot / enable **OpenToonz** in
   *Project → Project Settings → Plugins*.
4. Add an `OpenToonzPlayer` node, set `xsheet_path` to an exported
   JSON (try `sample/sample_xsheet.json`), enable `autoplay` or call
   `play()`.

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

Or build the resource in code:

```gdscript
var xsheet := OpenToonzXsheet.new()
xsheet.load_from_file("res://scene.json")
player.xsheet = xsheet
```

## JSON xsheet schema v1

Frames are **0-based**; a cell covers `start .. start + length - 1`.
Gaps are allowed ("nothing shown"). Unknown fields are ignored.

```json
{
  "schemaVersion": 1,
  "fps": 24,
  "frameCount": 48,
  "columns": [
    { "name": "A", "type": "level",
      "cells": [
        { "start": 0,  "length": 12, "label": "a_001",
          "texture": "res://art/a_001.png" },
        { "start": 12, "length": 12, "label": "a_002" }
      ] }
  ]
}
```

| Field | Type | Meaning |
|---|---|---|
| `schemaVersion` | int | Must be `1` |
| `fps` | number > 0 | Playback rate |
| `frameCount` | int > 0 | Valid frames `0 .. frameCount-1` |
| `columns[].name` / `.type` | string | Column name / kind (`level`, `camera`, …) |
| `cells[].start` / `.length` | int | First frame (0-based) / held frames |
| `cells[].label` | string | Drawing/level frame label |
| `cells[].texture` (or `.path`) | string, optional | Texture drawn for this cell |

## Build the GDExtension

CMake (fetches godot-cpp 4.2, or set `GODOT_CPP_DIR` / place a
checkout at `gdextension/godot-cpp/`):

```sh
cd gdextension
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
# Debug: -DCMAKE_BUILD_TYPE=Debug (template_debug library)
```

SCons equivalent:

```sh
cd gdextension
git clone --branch 4.2 https://github.com/godotengine/godot-cpp
scons platform=linux target=template_release arch=x86_64
```

Output: `addons/opentoonz/bin/libopentoonz.<platform>.<target>.<arch>.*`
matching `addons/opentoonz/opentoonz.gdextension` (Linux/Windows
x86_64 debug+release, macOS universal debug+release). A GitHub
Actions workflow building all three is prepared for manual commit
(the connector cannot push workflow files).

Parser test (no Godot needed):

```sh
cd gdextension/tests
g++ -std=c++17 -I../src test_xsheet_data.cpp ../src/xsheet_data.cpp -o /tmp/test_xsheet
/tmp/test_xsheet ../../sample/sample_xsheet.json
```

## Layout

```
plugins/godot/
├── README.md
├── addons/opentoonz/       installable addon (copy into res://addons/)
│   ├── opentoonz.gdextension
│   ├── bin/                built native libraries land here
│   ├── plugin.cfg / plugin.gd
│   └── opentoonz_player.gd / opentoonz_canvas.gd   GDScript fallback
├── sample/sample_xsheet.json
├── example/main.tscn + main.gd
└── gdextension/            native sources + build
    ├── CMakeLists.txt / SConstruct
    ├── opentoonz.gdextension   (same file as in addons/)
    ├── src/                register_types, xsheet_data (parser),
    │                       opentoonz_xsheet, opentoonz_player, canvas
    └── tests/test_xsheet_data.cpp
```
