# OpenToonz Next — Tahoma theme, Web, Packages, 35mm FX

- **Theme/layout:** Tahoma2D-inspired flat surfaces, single blue accent,
  high-contrast timeline/xsheet tokens, ModernTimeline vertical scrolling and
  a minimum-height contract so the dock under the Xsheet is not clipped.
- **Web companion (`web/`):** canvas, xsheet 1s/2s/3s, onion skin, Godot
  JSON v1 import/export, OPFS/IndexedDB 1 MiB chunking for huge projects,
  Web Worker, video frame extraction, rotoscoping masks, and a freestanding
  C++ WebAssembly FX kernel (`web/wasm/build.sh`, clang wasm32). This is a
  companion, not a full Qt port: no `.tnz/.pli/.tlv`, cleanup/ink&paint or
  FX node graph in the browser yet.
- **Python Package Manager (`tools/package_manager.py`):** Krita-style
  manifest/registry/install/enable/run with checksums and a declared sandbox
  (timeout enforced; network isolation best-effort). See
  `docs/PACKAGE_MANAGER.md`.
- **FX (`fx/`):** 1990s cel-camera 35mm GLSL (grain, halation, gate weave,
  flicker, vignette, chromatic aberration, cel shadow), NTSC/PAL broadcast,
  rotoscope shader/presets, and `tools/extract_frames.py` (ffmpeg).
  See `docs/FX_35MM.md`. Shaders are not yet wired into the C++ FX stack.
