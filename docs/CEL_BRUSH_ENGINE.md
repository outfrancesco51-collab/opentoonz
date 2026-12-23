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
- Tests/benchmark: `celbrush/tests/test_celbrush.cpp` (closed box,
  3px-gap leak rollback, close-gap seal, multi-area, 1920x1080 fill timing).

## Timeline at half canvas
Default Timeline room geometry: timeline top at half the 1080 room
(`room2.ini` 560..987). `Room::showEvent` migration (layoutVersion 3):
a restored Timeline shorter than 45% of the room is raised to half the
room height once via minimum+redistribute, then the 180px minimum is
restored so manual shrinking still works.

## Honest limits
- Qt desktop tools are not yet rewired to `celbrush.h` (the native core is real; native Brush/Fill tool integration is the next step on this
  branch, needs a Qt build + screenshot proof).
- Multi-layer reference
  selection (CSP reference folder) is modelled in the core API (any mask)
  but not yet exposed as UI.
