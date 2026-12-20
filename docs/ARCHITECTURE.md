# OpenToonz Next – Architecture Overview

## High-level Goals

1. **UI Layer** – Modern, themeable, dockable interface (Phase 1)
2. **Core** – Floating-point image buffers + color management (Phase 2)
3. **FX / Compositing** – Node graph + cinematic / cel shaders (Phase 2)
4. **Audio** – Full timeline editing + DSP (Phase 3)
5. **Godot Bridge** – GDExtension + exporters (Phase 4)

## Current OpenToonz Structure (reference)

```
toonz/sources/
├── tnzcore/          # Low-level types, rasters, geometry, I/O
├── tnzbase/          # Parameters, FX interfaces
├── toonzlib/         # Scene, Xsheet, levels, animation logic
├── toonzqt/          # Qt UI components, panels, viewers
├── tnztools/         # Brush, tools
├── stdfx/            # Standard effects
├── sound/            # Current audio handling
├── image/            # Image format support
└── toonz/            # Main application, MainWindow, Rooms
```

## Planned Changes

### UI (toonzqt + toonz)

- Introduce `ThemeManager` singleton
- Replace / wrap custom DockLayout with **Qt Advanced Docking System** (ADS)
- Keep `TPanel` as the abstract panel interface for compatibility
- New modern Timeline widget that can host both drawing levels and audio tracks
- Room system remains, but layouts become more flexible and theme-aware

### Core (tnzcore)

```cpp
// Conceptual new types
struct TPixelF {
  float r, g, b, m;   // premultiplied or straight alpha
};

class TRasterFP : public TRaster {
  // float32 (or half) storage, tile support, etc.
};
```

- All internal rendering prefers `TRasterFP`
- Legacy 8/16-bit rasters kept for compatibility with conversion layer
- OCIO integrated at the color pipeline level

### FX System

- Existing `stdfx` nodes converted to float
- New node graph backend (or major upgrade of Schematic)
- Shader library for cel look and 35mm film emulation

### Audio

- Expand `sound/` and Xsheet sound columns into full multi-track audio engine
- Waveform rendering, non-destructive clips, automation curves
- Lightweight DSP chain

### Godot Plugin

```
godot-plugin/
├── gdextension/          # C++ side (godot-cpp)
├── addons/opentoonz/     # Godot EditorPlugin + nodes
└── docs/
```

## Branch Strategy

- `master` – stays close to upstream for now
- `ui-modern` – current work
- Later: `core-float`, `audio-timeline`, `godot-plugin`

## Key Principles

- Incremental changes with feature flags where possible
- Preserve scene file compatibility as long as feasible
- Document every major architectural decision in this file or ADR-style notes
