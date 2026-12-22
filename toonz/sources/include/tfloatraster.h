#pragma once

#ifndef T_FLOAT_RASTER_INCLUDED
#define T_FLOAT_RASTER_INCLUDED

//=============================================================================
// tfloatraster.h - Floating-point core (initial step, ui-modern branch)
//
// Conversions and basic operations between the existing integer pixel
// types (TPixel32 / TPixel64) and the existing floating-point pixel type
// TPixelF, plus whole-raster conversions using the existing TRasterFP
// (= TRasterPT<TPixelF>) raster type.
//
// Scope / honesty notes:
//  - This is a conversion + arithmetic layer only. It does NOT integrate
//    OpenColorIO (or any other color-management system), does NOT perform
//    color-space / transfer-function conversion, and does NOT change the
//    renderer, the FX system or level storage. Values are simply scaled
//    to/from the [0,1] float range (TPixelF::maxChannelValue == 1.f).
//  - Float pixels may hold values outside [0,1] (HDR-style headroom);
//    only the conversions back to integer pixels clamp to [0,1].
//=============================================================================

#include "traster.h"  // TPixel32, TPixel64, TPixelF, TRaster32P/64P/FP

// Same export pattern as tpixel.h: this module lives in common/tcolor and
// is built into tnzcore, which defines TCOLOR_EXPORTS (see
// toonz/sources/tnzcore/CMakeLists.txt). traster.h above redefined DVAPI
// for TRASTER_EXPORTS, so redefine it here for this header.
#undef DVAPI
#undef DVVAR
#ifdef TCOLOR_EXPORTS
#define DVAPI DV_EXPORT_API
#define DVVAR DV_EXPORT_VAR
#else
#define DVAPI DV_IMPORT_API
#define DVVAR DV_IMPORT_VAR
#endif

namespace TFloat {

//-----------------------------------------------------------------------------
// Single-pixel conversions
//
// Integer -> float: channel / maxChannelValue (255 or 65535), giving [0,1].
// Float -> integer: clamp to [0,1], scale, round to nearest. NaN input is
// treated as 0 so a stray NaN cannot produce undefined integer values.
//-----------------------------------------------------------------------------

DVAPI TPixelF toFloat(const TPixel32 &pix);
DVAPI TPixelF toFloat(const TPixel64 &pix);
DVAPI TPixel32 toPixel32(const TPixelF &pix);
DVAPI TPixel64 toPixel64(const TPixelF &pix);

//-----------------------------------------------------------------------------
// Whole-raster conversions
//
// The destination raster is newly allocated with the source dimensions;
// row stride (wrap) of both rasters is respected and lock()/unlock() are
// paired on both. A null source returns a null raster.
//-----------------------------------------------------------------------------

DVAPI TRasterFP toFloatRaster(const TRaster32P &src);
DVAPI TRasterFP toFloatRaster(const TRaster64P &src);
DVAPI TRaster32P toRaster32(const TRasterFP &src);
DVAPI TRaster64P toRaster64(const TRasterFP &src);

//-----------------------------------------------------------------------------
// Single-pixel operations (no clamping unless stated)
//-----------------------------------------------------------------------------

// Component-wise a + b (alpha included).
DVAPI TPixelF add(const TPixelF &a, const TPixelF &b);
// Component-wise a * s (alpha included).
DVAPI TPixelF mul(const TPixelF &a, float s);
// Component-wise a * b (same as TPixelF::operator*, provided for symmetry).
DVAPI TPixelF mul(const TPixelF &a, const TPixelF &b);
// Linear interpolation: a + (b - a) * t. t is not clamped.
DVAPI TPixelF mix(const TPixelF &a, const TPixelF &b, float t);
// rgb *= m; alpha unchanged. For straight -> premultiplied conversion.
DVAPI TPixelF premultiply(const TPixelF &pix);
// rgb /= m; alpha unchanged. Guard: if m == 0 the rgb channels are set
// to 0 (fully transparent pixel) instead of dividing by zero.
DVAPI TPixelF unpremultiply(const TPixelF &pix);
// Clamp every channel (alpha included) to [0,1]; NaN becomes 0.
DVAPI TPixelF clamp01(const TPixelF &pix);
// Rec. 709 luma coefficients applied to the values as stored. No
// color-space conversion is performed (see header notes on OCIO).
DVAPI float luminance(const TPixelF &pix);

//-----------------------------------------------------------------------------
// In-place raster operations
//
// Return false (and change nothing) when a required raster is null or,
// for the two-raster operations, when dimensions differ.
//-----------------------------------------------------------------------------

DVAPI bool addInPlace(const TRasterFP &dst, const TRasterFP &src);
DVAPI bool scaleInPlace(const TRasterFP &raster, float s);
DVAPI bool mixInPlace(const TRasterFP &dst, const TRasterFP &src, float t);
DVAPI bool premultiplyInPlace(const TRasterFP &raster);
DVAPI bool unpremultiplyInPlace(const TRasterFP &raster);
DVAPI bool clamp01InPlace(const TRasterFP &raster);

//-----------------------------------------------------------------------------
// Self-check (no test framework required)
//
// Verifies 8-bit and 16-bit round-trips (exact for every value at 8-bit,
// sampled at 16-bit), clamping/rounding on the way back, the pixel
// operations above, the unpremultiply m == 0 guard, and whole-raster
// conversions including a non-trivial row stride. Returns true only if
// every check passes. Intended to be called from a unit test or a debug
// startup check; it allocates only small temporary rasters.
//-----------------------------------------------------------------------------

DVAPI bool selfCheck();

}  // namespace TFloat

#endif  // T_FLOAT_RASTER_INCLUDED
