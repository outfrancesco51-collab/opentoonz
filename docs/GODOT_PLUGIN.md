# Godot Plugin (Phase 4 preview)

## Goal

Allow OpenToonz to be used inside Godot for 2D animation production.

Two complementary approaches:

1. **High-quality exporter / importer**
   - OpenToonz scene / levels → Godot SpriteFrames, AnimationPlayer, Skeleton2D
   - Round-trip friendly where possible

2. **GDExtension**
   - Compile a subset of the OpenToonz core (renderer, brush engine, timeline) as a shared library
   - Expose `OpenToonzCanvas`, `OpenToonzPlayer` and an EditorPlugin
   - Artists can draw and animate with OpenToonz tools directly inside the Godot editor

## Planned repository layout

```
godot-plugin/
├── gdextension/          # C++ (godot-cpp)
├── addons/opentoonz/     # Godot side (GDScript + EditorPlugin)
└── docs/
```

## Status

Placeholder documentation. Work begins after Core float and a stable ModernTimeline exist.
