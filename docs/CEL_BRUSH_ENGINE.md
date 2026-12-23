# Cel Brush Engine (1-bit) + PaintMan/CSP-style fill

Branch `brush-engine-cel`. Research basis (2026-12-23):
- Studio cel lineart is drawn **without anti-aliasing**: binary main lines,
  coloured boundary lines, shadow markup; PaintMan/OpenToonz export keeps
  cels binary (main-line plane + colour plane). Halftone pixels appear if
  opacity < 255, so cel tools must force full opacity + threshold.
  https://tips.clip-studio.com/en-us/articles/1650
  https://help.clip-studio.com/en-us/manual_en/600_animation/Export_animation.htm
- CSP fill: reference layer/folder, close gap, area scaling, follow
  adjacent pixel, colour margin 0 for cel work, enclose/lasso/leftover pen.
  https://help.clip-studio.com/en-us/manual_en/420_fill/Fill_Tool.htm
  https://help.clip-studio.com/en-us/manual_en/420_fill/Advanced_Fill.htm

## Implemented
- `celbrush/include/celbrush.h` — header-only C++17 core:
  `threshold1bit`, `CelBrush` (hard stamp, coverage threshold, pressure
  gamma/min-size, EMA stabilizer, interpolated stamps), `dilate`
  (separable close-gap), `CelFill` (reference-mask barrier, scanline-span
  flood, tiled seed runs, multi-area seeds, dilated-barrier cache keyed by
  reference version, area scaling under the line, leak guard with rollback).
- `web/js/celbrush.js` — same algorithms for the browser; wired into the
  web editor as **Cel 1-bit** brush + **Cel fill** tools (threshold,
  stabilizer, close-gap, leak-guard controls). Colour bakes under lineart.
- `web/wasm/cel_kernel.cpp` + `build_cel.sh` — WASM exports
  `cel_threshold`/`cel_fill` from the same C++ core; JS is the fallback.
- Tests/benchmark: `celbrush/tests/test_celbrush.cpp`,
  `web/tests/test_celbrush.mjs` (closed box, 3px-gap leak rollback,
  close-gap seal, multi-area, 1920x1080 fill timing).

## Timeline at half canvas
Default Timeline room geometry: timeline top at half the 1080 room
(`room2.ini` 560..987). `Room::showEvent` migration (layoutVersion 3):
a restored Timeline shorter than 45% of the room is raised to half the
room height once via minimum+redistribute, then the 180px minimum is
restored so manual shrinking still works. Web: Xsheet docked below the
canvas at 50% of the stage height.

## Launch OpenToonz in the browser
Local: `python3 -m http.server -d web 8000` → http://localhost:8000
GitHub Pages: workflow ready in `docs/pages-workflow.yml`; move it to
`.github/workflows/pages.yml` (connector cannot push workflow files),
enable Pages (GitHub Actions source). Expected URL:
https://outfrancesco51-collab.github.io/opentoonz/

## Honest limits
- Qt desktop tools are not yet rewired to `celbrush.h` (core + web + WASM
  are real; native Brush/Fill tool integration is the next step on this
  branch, needs a Qt build + screenshot proof).
- WASM binary is built by `build_cel.sh`/CI, not committed (connector
  pushes UTF-8 only); the web app runs the identical JS algorithms.
- Fill reference = current drawing's lineart in web; multi-layer reference
  selection (CSP reference folder) is modelled in the core API (any mask)
  but not yet exposed as UI.
