//=============================================================================
// tfloatraster.cpp - Floating-point core (initial step, ui-modern branch)
// See tfloatraster.h for scope: conversions + basic arithmetic only.
// No OpenColorIO / color-management integration is performed here.
//=============================================================================

#include "tfloatraster.h"

#include <algorithm>
#include <cmath>

namespace TFloat {

namespace {

// Clamp to [0,1]; NaN (for which both comparisons are false) becomes 0.
inline float clampUnit(float v) {
  if (!(v >= 0.f)) return 0.f;
  if (v > 1.f) return 1.f;
  return v;
}

inline TPixel32::Channel toChannel32(float v) {
  const float scaled =
      clampUnit(v) * static_cast<float>(TPixel32::maxChannelValue);
  return static_cast<TPixel32::Channel>(std::lround(scaled));
}

inline TPixel64::Channel toChannel64(float v) {
  const float scaled =
      clampUnit(v) * static_cast<float>(TPixel64::maxChannelValue);
  return static_cast<TPixel64::Channel>(std::lround(scaled));
}

// RAII lock so every early return still unlocks. Works for any
// TRasterPT<T>: lock()/unlock() come from TRaster.
template <class RasterP>
struct RasterLock {
  const RasterP &raster;
  explicit RasterLock(const RasterP &r) : raster(r) { raster->lock(); }
  ~RasterLock() { raster->unlock(); }
  RasterLock(const RasterLock &)            = delete;
  RasterLock &operator=(const RasterLock &) = delete;
};

// Generic whole-raster conversion: allocates dst with src dimensions and
// converts pixel by pixel, respecting each raster's row stride (wrap)
// through pixels(y). Returns a null raster for a null source.
template <class SrcP, class DstP, class Convert>
DstP convertRaster(const SrcP &src, Convert convert) {
  if (!src.getPointer()) return DstP();
  DstP dst(src->getLx(), src->getLy());
  RasterLock<SrcP> srcLock(src);
  RasterLock<DstP> dstLock(dst);
  for (int y = 0; y < src->getLy(); ++y) {
    const typename SrcP::Pixel *srcRow = src->pixels(y);
    typename DstP::Pixel *dstRow       = dst->pixels(y);
    for (int x = 0; x < src->getLx(); ++x) dstRow[x] = convert(srcRow[x]);
  }
  return dst;
}

// Generic in-place unary operation over a float raster.
template <class Op>
bool forEachPixel(const TRasterFP &raster, Op op) {
  if (!raster.getPointer()) return false;
  RasterLock<TRasterFP> lock(raster);
  for (int y = 0; y < raster->getLy(); ++y) {
    TPixelF *row = raster->pixels(y);
    for (int x = 0; x < raster->getLx(); ++x) row[x] = op(row[x]);
  }
  return true;
}

// Generic in-place binary operation: dst = op(dst, src).
template <class Op>
bool forEachPixelPair(const TRasterFP &dst, const TRasterFP &src, Op op) {
  if (!dst.getPointer() || !src.getPointer()) return false;
  if (dst->getLx() != src->getLx() || dst->getLy() != src->getLy())
    return false;
  RasterLock<TRasterFP> dstLock(dst);
  RasterLock<TRasterFP> srcLock(src);
  for (int y = 0; y < dst->getLy(); ++y) {
    TPixelF *dstRow       = dst->pixels(y);
    const TPixelF *srcRow = src->pixels(y);
    for (int x = 0; x < dst->getLx(); ++x) dstRow[x] = op(dstRow[x], srcRow[x]);
  }
  return true;
}

bool nearlyEqual(float a, float b, float eps = 1e-6f) {
  return std::fabs(a - b) <= eps;
}

bool nearPixel(const TPixelF &a, const TPixelF &b, float eps = 1e-6f) {
  return nearlyEqual(a.r, b.r, eps) && nearlyEqual(a.g, b.g, eps) &&
         nearlyEqual(a.b, b.b, eps) && nearlyEqual(a.m, b.m, eps);
}

}  // namespace

//-----------------------------------------------------------------------------
// Single-pixel conversions
//-----------------------------------------------------------------------------

TPixelF toFloat(const TPixel32 &pix) {
  const float inv = 1.f / static_cast<float>(TPixel32::maxChannelValue);
  return TPixelF(pix.r * inv, pix.g * inv, pix.b * inv, pix.m * inv);
}

TPixelF toFloat(const TPixel64 &pix) {
  const float inv = 1.f / static_cast<float>(TPixel64::maxChannelValue);
  return TPixelF(pix.r * inv, pix.g * inv, pix.b * inv, pix.m * inv);
}

TPixel32 toPixel32(const TPixelF &pix) {
  return TPixel32(toChannel32(pix.r), toChannel32(pix.g), toChannel32(pix.b),
                  toChannel32(pix.m));
}

TPixel64 toPixel64(const TPixelF &pix) {
  return TPixel64(toChannel64(pix.r), toChannel64(pix.g), toChannel64(pix.b),
                  toChannel64(pix.m));
}

//-----------------------------------------------------------------------------
// Whole-raster conversions
//-----------------------------------------------------------------------------

TRasterFP toFloatRaster(const TRaster32P &src) {
  return convertRaster<TRaster32P, TRasterFP>(
      src, [](const TPixel32 &p) { return toFloat(p); });
}

TRasterFP toFloatRaster(const TRaster64P &src) {
  return convertRaster<TRaster64P, TRasterFP>(
      src, [](const TPixel64 &p) { return toFloat(p); });
}

TRaster32P toRaster32(const TRasterFP &src) {
  return convertRaster<TRasterFP, TRaster32P>(
      src, [](const TPixelF &p) { return toPixel32(p); });
}

TRaster64P toRaster64(const TRasterFP &src) {
  return convertRaster<TRasterFP, TRaster64P>(
      src, [](const TPixelF &p) { return toPixel64(p); });
}

//-----------------------------------------------------------------------------
// Single-pixel operations
//-----------------------------------------------------------------------------

TPixelF add(const TPixelF &a, const TPixelF &b) {
  return TPixelF(a.r + b.r, a.g + b.g, a.b + b.b, a.m + b.m);
}

TPixelF mul(const TPixelF &a, float s) {
  return TPixelF(a.r * s, a.g * s, a.b * s, a.m * s);
}

TPixelF mul(const TPixelF &a, const TPixelF &b) { return a * b; }

TPixelF mix(const TPixelF &a, const TPixelF &b, float t) {
  return TPixelF(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
                 a.b + (b.b - a.b) * t, a.m + (b.m - a.m) * t);
}

TPixelF premultiply(const TPixelF &pix) {
  return TPixelF(pix.r * pix.m, pix.g * pix.m, pix.b * pix.m, pix.m);
}

TPixelF unpremultiply(const TPixelF &pix) {
  if (pix.m == 0.f) return TPixelF(0.f, 0.f, 0.f, pix.m);
  const float inv = 1.f / pix.m;
  return TPixelF(pix.r * inv, pix.g * inv, pix.b * inv, pix.m);
}

TPixelF clamp01(const TPixelF &pix) {
  return TPixelF(clampUnit(pix.r), clampUnit(pix.g), clampUnit(pix.b),
                 clampUnit(pix.m));
}

float luminance(const TPixelF &pix) {
  // Rec. 709 coefficients, applied to the stored values as-is.
  return 0.2126f * pix.r + 0.7152f * pix.g + 0.0722f * pix.b;
}

//-----------------------------------------------------------------------------
// In-place raster operations
//-----------------------------------------------------------------------------

bool addInPlace(const TRasterFP &dst, const TRasterFP &src) {
  return forEachPixelPair(
      dst, src, [](const TPixelF &a, const TPixelF &b) { return add(a, b); });
}

bool scaleInPlace(const TRasterFP &raster, float s) {
  return forEachPixel(raster, [s](const TPixelF &p) { return mul(p, s); });
}

bool mixInPlace(const TRasterFP &dst, const TRasterFP &src, float t) {
  return forEachPixelPair(dst, src, [t](const TPixelF &a, const TPixelF &b) {
    return mix(a, b, t);
  });
}

bool premultiplyInPlace(const TRasterFP &raster) {
  return forEachPixel(raster, [](const TPixelF &p) { return premultiply(p); });
}

bool unpremultiplyInPlace(const TRasterFP &raster) {
  return forEachPixel(raster,
                      [](const TPixelF &p) { return unpremultiply(p); });
}

bool clamp01InPlace(const TRasterFP &raster) {
  return forEachPixel(raster, [](const TPixelF &p) { return clamp01(p); });
}

//-----------------------------------------------------------------------------
// Self-check
//-----------------------------------------------------------------------------

bool selfCheck() {
  // 8-bit round-trip must be exact for every channel value.
  for (int v = 0; v <= TPixel32::maxChannelValue; ++v) {
    const TPixel32 in(v, 255 - v, v / 2, v);
    const TPixel32 out = toPixel32(toFloat(in));
    if (!(out == in)) return false;
  }

  // 16-bit round-trip: exact on a dense sample plus the extremes.
  // (Float has ~24 bits of mantissa, so v/65535 rounded back is exact.)
  for (int v = 0; v <= TPixel64::maxChannelValue; v += 257) {
    const TPixel64 in(v, 65535 - v, v / 3, v);
    const TPixel64 out = toPixel64(toFloat(in));
    if (!(out == in)) return false;
  }
  {
    const TPixel64 in(65535, 0, 32768, 65535);
    if (!(toPixel64(toFloat(in)) == in)) return false;
  }

  // Known values, clamping and rounding on the way back.
  if (!nearPixel(toFloat(TPixel32(255, 0, 128, 255)),
                 TPixelF(1.f, 0.f, 128.f / 255.f, 1.f)))
    return false;
  if (!(toPixel32(TPixelF(2.f, -1.f, 0.5f, 1.f)) ==
        TPixel32(255, 0, 128, 255)))  // 0.5 * 255 = 127.5 -> rounds to 128
    return false;
  if (!(toPixel64(TPixelF(1.f, 0.f, 0.5f, 1.f)) ==
        TPixel64(65535, 0, 32768, 65535)))  // 0.5 * 65535 = 32767.5 -> 32768
    return false;

  // Pixel operations.
  const TPixelF a(0.2f, 0.4f, 0.6f, 0.5f);
  const TPixelF b(0.1f, 0.2f, 0.3f, 0.25f);
  if (!nearPixel(add(a, b), TPixelF(0.3f, 0.6f, 0.9f, 0.75f))) return false;
  if (!nearPixel(mul(a, 2.f), TPixelF(0.4f, 0.8f, 1.2f, 1.0f))) return false;
  if (!nearPixel(mul(a, b), TPixelF(0.02f, 0.08f, 0.18f, 0.125f))) return false;
  if (!nearPixel(mix(a, b, 0.f), a)) return false;
  if (!nearPixel(mix(a, b, 1.f), b)) return false;
  if (!nearPixel(mix(a, b, 0.5f), TPixelF(0.15f, 0.3f, 0.45f, 0.375f)))
    return false;
  if (!nearPixel(clamp01(TPixelF(2.f, -0.5f, 0.5f, 1.5f)),
                 TPixelF(1.f, 0.f, 0.5f, 1.f)))
    return false;
  if (!nearlyEqual(luminance(TPixelF(1.f, 1.f, 1.f, 1.f)), 1.f)) return false;
  if (!nearlyEqual(luminance(TPixelF(0.f, 0.f, 0.f, 1.f)), 0.f)) return false;

  // Premultiply / unpremultiply, including the m == 0 guard.
  if (!nearPixel(premultiply(a), TPixelF(0.1f, 0.2f, 0.3f, 0.5f))) return false;
  if (!nearPixel(unpremultiply(premultiply(a)), a)) return false;
  if (!nearPixel(unpremultiply(TPixelF(0.7f, 0.7f, 0.7f, 0.f)),
                 TPixelF(0.f, 0.f, 0.f, 0.f)))
    return false;

  // Whole-raster conversion round-trip (odd size on purpose).
  TRaster32P src32(7, 5);
  {
    RasterLock<TRaster32P> lock(src32);
    for (int y = 0; y < src32->getLy(); ++y) {
      TPixel32 *row = src32->pixels(y);
      for (int x = 0; x < src32->getLx(); ++x)
        row[x] = TPixel32(x * 30, y * 50, (x + y) * 20, 255 - x * 10);
    }
  }
  TRasterFP asFloat = toFloatRaster(src32);
  if (!asFloat.getPointer()) return false;
  if (asFloat->getLx() != 7 || asFloat->getLy() != 5) return false;
  TRaster32P back32 = toRaster32(asFloat);
  if (!back32.getPointer()) return false;
  {
    RasterLock<TRaster32P> srcLock(src32);
    RasterLock<TRaster32P> backLock(back32);
    for (int y = 0; y < src32->getLy(); ++y) {
      const TPixel32 *srcRow  = src32->pixels(y);
      const TPixel32 *backRow = back32->pixels(y);
      for (int x = 0; x < src32->getLx(); ++x)
        if (!(srcRow[x] == backRow[x])) return false;
    }
  }

  // 64-bit raster round-trip on one pixel value set.
  TRaster64P src64(3, 2);
  {
    RasterLock<TRaster64P> lock(src64);
    for (int y = 0; y < src64->getLy(); ++y) {
      TPixel64 *row = src64->pixels(y);
      for (int x = 0; x < src64->getLx(); ++x)
        row[x] = TPixel64(x * 20000, y * 30000, 12345, 65535);
    }
  }
  TRaster64P back64 = toRaster64(toFloatRaster(src64));
  if (!back64.getPointer()) return false;
  {
    RasterLock<TRaster64P> srcLock(src64);
    RasterLock<TRaster64P> backLock(back64);
    for (int y = 0; y < src64->getLy(); ++y) {
      const TPixel64 *srcRow  = src64->pixels(y);
      const TPixel64 *backRow = back64->pixels(y);
      for (int x = 0; x < src64->getLx(); ++x)
        if (!(srcRow[x] == backRow[x])) return false;
    }
  }

  // In-place raster operations + null / size-mismatch guards.
  TRasterFP work(2, 2);
  {
    RasterLock<TRasterFP> lock(work);
    for (int y = 0; y < work->getLy(); ++y) {
      TPixelF *row = work->pixels(y);
      for (int x = 0; x < work->getLx(); ++x) row[x] = a;
    }
  }
  if (!premultiplyInPlace(work)) return false;
  if (!unpremultiplyInPlace(work)) return false;
  if (!scaleInPlace(work, 1.f)) return false;
  if (!clamp01InPlace(work)) return false;
  {
    RasterLock<TRasterFP> lock(work);
    if (!nearPixel(work->pixels(0)[0], a)) return false;
  }
  TRasterFP other(2, 2);
  if (!addInPlace(work, other)) return false;  // other is transparent black
  if (!mixInPlace(work, other, 0.f)) return false;
  TRasterFP wrongSize(3, 2);
  if (addInPlace(work, wrongSize)) return false;
  TRasterFP nullRaster;
  if (clamp01InPlace(nullRaster)) return false;
  if (toFloatRaster(TRaster32P()).getPointer() != nullptr) return false;

  return true;
}

}  // namespace TFloat
