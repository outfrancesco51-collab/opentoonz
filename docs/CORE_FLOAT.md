# Floating-point core (initial step)

Status: **initial conversion/arithmetic layer implemented** on the
`ui-modern` branch. This document describes what actually exists; the
renderer/FX/storage migration and color management are still future work.

## What already existed upstream (reused, not reinvented)

- `TPixelF` (`toonz/sources/include/tpixel.h`): float `r,g,b,m`,
  `maxChannelValue == 1.f`, component-wise `operator*`.
- `TPixel32` (uchar channels, max 255) and `TPixel64` (ushort channels,
  max 65535).
- `TRasterFP = TRasterPT<TPixelF>` (`toonz/sources/include/traster.h`),
  with `TRaster::lock()/unlock()`, `getLx()/getLy()/getWrap()` and
  `TRasterT<T>::pixels(y)`.

## What was added

- `toonz/sources/include/tfloatraster.h`
- `toonz/sources/common/tcolor/tfloatraster.cpp`
- Registered in `toonz/sources/tnzcore/CMakeLists.txt` (`HEADERS` /
  `SOURCES`, next to `tpixel.h` / `tpixel.cpp`). Export pattern matches
  `tpixel.h`: `DVAPI` driven by `TCOLOR_EXPORTS`, which tnzcore defines.

API, in namespace `TFloat`:

| Function | Behaviour |
|---|---|
| `toFloat(TPixel32)` / `toFloat(TPixel64)` | channel / 255 resp. / 65535 → [0,1] |
| `toPixel32(TPixelF)` / `toPixel64(TPixelF)` | clamp [0,1], scale, round to nearest; NaN → 0 |
| `toFloatRaster(TRaster32P/64P)` | new `TRasterFP`, stride-aware, lock/unlock paired |
| `toRaster32(TRasterFP)` / `toRaster64(TRasterFP)` | inverse; null in → null out |
| `add`, `mul` (scalar and pixel), `mix` (lerp, t unclamped) | component-wise, alpha included, no clamping |
| `premultiply` / `unpremultiply` | rgb ×/÷ m; unpremultiply guards `m == 0` → rgb = 0 |
| `clamp01` | every channel to [0,1]; NaN → 0 |
| `luminance` | Rec. 709 coefficients on stored values |
| `addInPlace`, `scaleInPlace`, `mixInPlace`, `premultiplyInPlace`, `unpremultiplyInPlace`, `clamp01InPlace` | whole-raster, return `false` on null / size mismatch |
| `selfCheck()` | framework-free verification (see below) |

Float pixels may hold values outside [0,1] (headroom for future HDR
work); only conversion back to integer pixels clamps.

`TFloat::selfCheck()` verifies: exact 8-bit round-trip for every value,
sampled + extreme 16-bit round-trips, clamping/rounding, all pixel
operations, the `m == 0` guard, whole-raster round-trips (32- and
64-bit) and the null/size-mismatch guards. It returns `bool` and can be
called from a unit test or a debug startup check; no test framework is
required. It is not wired into the application startup yet.

## Explicitly NOT done

- **OpenColorIO is not integrated.** No color-space or transfer-function
  conversion happens anywhere in this layer; values are scaled linearly
  to/from [0,1] and `luminance` applies Rec. 709 coefficients to the
  stored values as-is. Any OCIO work is a separate, future step.
- Renderer (SceneViewer, preview, final output) still works on the
  existing integer paths; nothing calls `TFloat` yet.
- FX system (`stdfx`) nodes do not accept/produce float rasters yet.
- Level storage is unchanged (no float levels, no half-float path,
  no tile/cache integration for `TRasterFP` beyond what already existed).

## Suggested next steps

1. Call `TFloat::selfCheck()` from the existing test setup / CI.
2. Convert one preview path end-to-end (32 → FP → operate → 32) behind
   a flag and compare output.
3. Decide the color-management approach (OCIO) before any FX migration,
   so float values get a defined color space instead of "scaled sRGB".
