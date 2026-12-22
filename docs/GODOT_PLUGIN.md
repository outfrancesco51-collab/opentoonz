# Godot plugin (initial version)

Status: **initial plugin implemented** under `plugins/godot/` on the
`ui-modern` branch. Full usage, build instructions and the JSON schema
contract live in [`plugins/godot/README.md`](../plugins/godot/README.md);
this page is the summary.

## What exists

- **GDScript addon** (`plugins/godot/addons/opentoonz/`, Godot 4):
  `EditorPlugin` registering `OpenToonzPlayer` and `OpenToonzCanvas`.
  - `OpenToonzPlayer` (Node2D) is real: loads xsheet JSON schema v1
    (`fps`, `frameCount`, `columns[{name,type,cells[{start,length,label}]}]`),
    play/pause/stop/seek, `frame_changed` signal, `active_cells()`,
    schematic drawing of the active cells. It plays **timing**, it does
    not render OpenToonz drawings.
  - `OpenToonzCanvas` (Node2D) is an honest stub: checkerboard + border,
    `is_stub() == true`, no drawing tools.
- **Sample** `plugins/godot/sample/sample_xsheet.json` (valid schema v1).
- **GDExtension** (`plugins/godot/gdextension/`): standalone CMake
  project against godot-cpp 4.2 with minimal native classes
  `OpenToonzPlayerNative` (fps/frame properties, play/pause/seek,
  `frame_changed`; no JSON parsing yet) and `OpenToonzCanvasNative`
  (stub). It is **not** connected to the main OpenToonz CMake build and
  does not link tnzcore.

## What does not exist yet

- OpenToonz-side exporter producing schema v1 JSON (schema in the plugin
  README is the contract for that future exporter).
- SpriteFrames / AnimationPlayer / Skeleton2D conversion, level
  rendering, round-trip editing.
- Drawing with OpenToonz tools inside Godot; any native core reuse.

## Next steps

1. Exporter in OpenToonz writing schema v1 from a real xsheet.
2. Player option to drive Sprite2D/AnimatedSprite2D frames from
   `active_cells()` labels.
3. Only then evaluate native core reuse (renderer/brush) in the
   GDExtension.
