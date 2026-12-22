# OpenToonz Next — Web companion

A browser companion to the OpenToonz fork, **not** a port of the Qt
application. It speaks the same Godot JSON xsheet schema v1 as
`plugins/godot` / `tools/godot_export.py`, so scenes move between desktop,
Godot and the browser. No build step, no dependencies.

## Run

```sh
cd web
python3 -m http.server 8000   # any static server; file:// blocks modules/workers
# open http://localhost:8000
```

## What works

- **Drawing canvas** — pressure-aware vector strokes (brush/eraser),
  coalesced pointer events, undo/redo. Strokes are stored as vectors in the
  project, not flattened pixels.
- **Xsheet** — columns × frames exposure sheet (windowed rendering, follows
  the playhead), click to select, hold +/−, delete cell, add drawing/column.
- **1s / 2s / 3s re-timing** — one click re-lays a column's drawings on
  ones/twos/threes, keeping order and drawings.
- **Onion skin** — previous drawings tinted red, next green, configurable
  count, opacity falloff.
- **Playback** — rAF clock at project fps, loop, scrub, ←/→, Space.
- **Godot schema v1 import/export** — exact contract from
  `plugins/godot/README.md` (`schemaVersion`, `fps`, `frameCount`,
  `columns[].cells[]{start,length,label,texture?}`, 0-based, gaps allowed).
  Export embeds drawings/masks in an `opentoonzWeb` extension field, which
  Godot ignores (unknown fields are ignored by the schema), making the web
  round-trip lossless. Plain Godot files import with an empty drawable
  drawing per label; `texture` references are preserved.
- **Huge-project storage** — projects serialise, split into **1 MiB chunks**
  with a manifest (chunk sizes + FNV-1a checksums, whole-project checksum),
  and save to **OPFS** (preferred) or **IndexedDB** (one transaction per
  chunk). Loading verifies every chunk; corruption is reported per chunk.
- **Web Worker** — FX and Godot export/chunking run off the main thread with
  transferable buffers.
- **Film FX, real WebAssembly** — grain, halation (bright-pass cross blur,
  warm add), vignette, chromatic aberration. `wasm/fx_kernel.cpp` is
  freestanding C++20 (no libc/libm) compiled with plain
  `clang++ --target=wasm32` to a 2.5 KB `fx_kernel.wasm`; `wasm/fx_glue.js`
  is the minimal loader. The worker uses WASM when available and falls back
  to the identical JS maths in `js/fx.js` (parity-tested, max diff 1/255).
  Rebuild with `wasm/build.sh` (needs LLVM clang + wasm-ld; no Emscripten).
- **Video → reference frames** — `<video>` + canvas frame stepping extracts
  frames into a semi-transparent `RotoRef` column for drawing over.
- **Rotoscoping (base)** — polygon mask keyframes, linear interpolation
  between keyframes (with polygon resampling when point counts differ),
  dashed overlay, mask rasterisation helper (`js/video.js: maskToCanvas`).

## Honest limits

- This is a **companion**, not OpenToonz in the browser: no `.tnz`/`.pli`/
  `.tlv` parsing, no vector-level (Toonz Vector) tools, no cleanup/ink &
  paint, no FX node graph, no camera moves, no audio, no render farm.
  Interchange is the Godot v1 JSON only.
- Export is single-frame PNG + Godot JSON; no video/sequence export yet
  (the worker + chunking are the foundation for it).
- Video frame extraction seeks to the nearest presented frame; exact
  frame accuracy depends on the codec/browser. Reference frames are JPEG
  data URLs inside the project (hence chunked storage matters).
- Roto masks are single-polygon, linear interpolation, no tracking, no
  feathered composite in the UI yet (helper exists).
- OPFS/IndexedDB quotas are browser-managed; "enormous" means chunked and
  verifiable, not unlimited. Persist with `navigator.storage.persist()`
  approval for durability (not requested automatically).
- WASM arena is fixed (96 MiB + 48 MiB scratch): frames above ~48 MiB RGBA
  (≈4K) fall back to JS FX.
- Not yet tested in a real browser by CI; logic, schema, chunking and the
  WASM kernel are Node-tested (`tests/test_logic.mjs`, 13 tests).

## Layout

```
index.html  css/app.css
js/model.js         pure project model: columns, cells, retime, onion, roto
js/schema.js        Godot v1 import/export (+ opentoonzWeb extension)
js/storage.js       1 MiB chunking + manifest, OPFS & IndexedDB backends
js/canvas-editor.js strokes, onion/roto rendering, undo/redo
js/timeline.js      windowed xsheet grid
js/video.js         <video> frame extraction, mask rasterisation
js/fx.js            JS film FX (fallback, parity with WASM)
js/worker.js        FX/export/chunking worker   js/worker-client.js  wrapper
js/app.js           UI wiring, playback
wasm/fx_kernel.cpp  freestanding C++ FX kernel  wasm/build.sh  wasm/fx_glue.js
wasm/fx_kernel.wasm prebuilt (2,482 bytes)
sample/sample_xsheet.json  Godot schema v1 sample (importable)
tests/test_logic.mjs       node tests/test_logic.mjs
```
