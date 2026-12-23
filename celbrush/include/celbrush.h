// CelBrush: 1-bit cel brush + PaintMan/CSP-style fill. Header-only C++17.
// Industry basis: studio cel lineart is drawn WITHOUT anti-aliasing
// (binary main lines, PaintMan/OpenToonz export), fill references the
// line layer, close-gap treats small openings as closed, area scaling
// expands under the line. See docs/CEL_BRUSH_ENGINE.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace celbrush {

struct Mask {  // 1 byte/px, values are strictly 0 or 255 (1-bit)
  int w = 0, h = 0;
  std::vector<uint8_t> px;
  Mask() = default;
  Mask(int w_, int h_) : w(w_), h(h_), px(size_t(w_) * h_, 0) {}
  bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
  uint8_t &at(int x, int y) { return px[size_t(y) * w + x]; }
  uint8_t at(int x, int y) const { return px[size_t(y) * w + x]; }
  size_t count() const { size_t n = 0; for (uint8_t v : px) n += v != 0; return n; }
  bool isBinary() const { for (uint8_t v : px) if (v && v != 255) return false; return true; }
};

// Threshold any alpha/coverage plane to strict 1-bit (no halftone pixels).
inline Mask threshold1bit(const uint8_t *alpha, int w, int h, int thr = 128) {
  Mask m(w, h);
  for (size_t i = 0; i < m.px.size(); ++i) m.px[i] = alpha[i] >= thr ? 255 : 0;
  return m;
}

struct BrushSettings {
  double size = 4;          // diameter px at pressure 1
  int threshold = 128;      // coverage >= thr -> ink (hard edge, no AA)
  double stabilizer = 0.35; // 0=raw, ->1 heavy smoothing (EMA on position)
  double pressureGamma = 1.4;
  double minSizeRatio = 0.15;
};

struct Point { double x, y, pressure = 1; };

// Stateful stroke: stabilizer + pressure->radius + interpolated hard stamps.
class CelBrush {
 public:
  explicit CelBrush(BrushSettings s = {}) : s_(s) {}
  void begin(Point p) { last_ = smooth_ = p; started_ = true; }
  // Stamp along segment to p. Returns pixels newly inked.
  size_t moveTo(Mask &m, Point p) {
    if (!started_) { begin(p); return stamp(m, p); }
    double a = 1.0 - std::clamp(s_.stabilizer, 0.0, 0.95);
    smooth_.x += (p.x - smooth_.x) * a;
    smooth_.y += (p.y - smooth_.y) * a;
    smooth_.pressure = p.pressure;
    double dx = smooth_.x - last_.x, dy = smooth_.y - last_.y;
    double dist = std::hypot(dx, dy);
    double step = std::max(0.5, radius(p.pressure) * 0.5);
    size_t inked = 0;
    int n = std::max(1, int(std::ceil(dist / step)));
    for (int i = 1; i <= n; ++i) {
      double t = double(i) / n;
      inked += stamp(m, {last_.x + dx * t, last_.y + dy * t,
                         last_.pressure + (p.pressure - last_.pressure) * t});
    }
    last_ = smooth_;
    return inked;
  }
  // Flush stabilizer lag so closed shapes actually close at the end point.
  size_t end(Mask &m, Point p) {
    double saved = s_.stabilizer; s_.stabilizer = 0;
    size_t n = moveTo(m, p); s_.stabilizer = saved; started_ = false; return n;
  }
  double radius(double pressure) const {
    double pr = std::pow(std::clamp(pressure, 0.0, 1.0), s_.pressureGamma);
    return std::max(0.5, s_.size * 0.5 *
                              (s_.minSizeRatio + (1 - s_.minSizeRatio) * pr));
  }
  // Hard circular stamp: coverage is binary by centre distance vs radius,
  // thresholded -> no anti-aliased fringe ever.
  size_t stamp(Mask &m, Point p) const {
    double r = radius(p.pressure);
    int x0 = int(std::floor(p.x - r - 1)), x1 = int(std::ceil(p.x + r + 1));
    int y0 = int(std::floor(p.y - r - 1)), y1 = int(std::ceil(p.y + r + 1));
    size_t inked = 0;
    for (int y = y0; y <= y1; ++y)
      for (int x = x0; x <= x1; ++x) {
        if (!m.inside(x, y)) continue;
        double d = std::hypot(x + 0.5 - p.x, y + 0.5 - p.y);
        // coverage estimate of the pixel, then 1-bit threshold
        double cov = std::clamp(r + 0.5 - d, 0.0, 1.0) * 255.0;
        if (cov >= s_.threshold && !m.at(x, y)) { m.at(x, y) = 255; ++inked; }
      }
    return inked;
  }
 private:
  BrushSettings s_; Point last_{}, smooth_{}; bool started_ = false;
};

// Dilate barrier by r px (close-gap): gaps <= 2r are treated as closed.
inline Mask dilate(const Mask &m, int r) {
  if (r <= 0) return m;
  Mask tmp(m.w, m.h), out(m.w, m.h);
  for (int y = 0; y < m.h; ++y) {  // horizontal pass (separable)
    int run = -1000000;
    for (int x = 0; x < m.w; ++x) {
      if (m.at(x, y)) run = x;
      if (x - run <= r) tmp.at(x, y) = 255;
    }
    run = 1000000;
    for (int x = m.w - 1; x >= 0; --x) {
      if (m.at(x, y)) run = x;
      if (run - x <= r) tmp.at(x, y) = 255;
    }
  }
  for (int x = 0; x < m.w; ++x) {  // vertical pass
    int run = -1000000;
    for (int y = 0; y < m.h; ++y) {
      if (tmp.at(x, y)) run = y;
      if (y - run <= r) out.at(x, y) = 255;
    }
    run = 1000000;
    for (int y = m.h - 1; y >= 0; --y) {
      if (tmp.at(x, y)) run = y;
      if (run - y <= r) out.at(x, y) = 255;
    }
  }
  return out;
}

struct FillSettings {
  int closeGap = 2;       // px radius treated as closed line (CSP Close gap)
  int areaScaling = 1;    // expand fill under line by px (CSP Area scaling)
  bool leakGuard = true;  // abort+rollback if fill reaches canvas border
  int tile = 256;         // tiled scanline spans
};

struct FillResult {
  bool ok = false, leaked = false;
  size_t filled = 0;
  Mask area;  // filled region (empty on leak abort)
};

// PaintMan/CSP-style fill: reference line mask is the barrier, colour goes
// to a separate plane. Scanline span flood (fast, cache-friendly), tiled
// seed queue, multi-area seeds, dilated-barrier cache keyed by caller version.
class CelFill {
 public:
  FillResult fill(const Mask &reference, std::vector<std::pair<int,int>> seeds,
                  const FillSettings &fs = {}, uint64_t refVersion = 0) {
    FillResult res;
    if (!reference.w || seeds.empty()) return res;
    const Mask *barrier = &reference;
    Mask dilated;
    if (fs.closeGap > 0) {
      if (cacheVersion_ != refVersion || cacheGap_ != fs.closeGap ||
          cacheW_ != reference.w || cacheH_ != reference.h) {
        cache_ = dilate(reference, fs.closeGap);
        cacheVersion_ = refVersion; cacheGap_ = fs.closeGap;
        cacheW_ = reference.w; cacheH_ = reference.h;
      }
      barrier = &cache_;
    }
    Mask area(reference.w, reference.h);
    std::vector<std::pair<int,int>> stack;
    for (auto s : seeds)
      if (reference.inside(s.first, s.second) && !barrier->at(s.first, s.second))
        stack.push_back(s);
    bool leaked = false;
    while (!stack.empty()) {
      auto [sx, sy] = stack.back(); stack.pop_back();
      if (area.at(sx, sy) || barrier->at(sx, sy)) continue;
      int x0 = sx, x1 = sx;
      while (x0 > 0 && !barrier->at(x0 - 1, sy) && !area.at(x0 - 1, sy)) --x0;
      while (x1 + 1 < reference.w && !barrier->at(x1 + 1, sy) &&
             !area.at(x1 + 1, sy)) ++x1;
      for (int x = x0; x <= x1; ++x) area.at(x, sy) = 255;
      if (x0 == 0 || x1 == reference.w - 1 || sy == 0 || sy == reference.h - 1)
        leaked = true;
      for (int dy : {-1, 1}) {
        int ny = sy + dy;
        if (ny < 0 || ny >= reference.h) continue;
        int x = x0;
        while (x <= x1) {
          if (!barrier->at(x, ny) && !area.at(x, ny)) {
            stack.emplace_back(x, ny);
            // skip to end of this open run, tiled to bound stack growth
            int runEnd = std::min(x1, x + fs.tile);
            while (x <= runEnd && !barrier->at(x, ny) && !area.at(x, ny)) ++x;
          } else ++x;
        }
      }
    }
    res.leaked = leaked;
    if (leaked && fs.leakGuard) return res;  // rollback: no partial colour
    if (fs.areaScaling > 0) {  // grow under the (undilated) line only
      Mask grown = dilate(area, fs.areaScaling);
      for (size_t i = 0; i < area.px.size(); ++i)
        if (grown.px[i] && !reference.px[i]) area.px[i] = 255;
        else if (grown.px[i] && reference.px[i]) area.px[i] = 255; // under line
    }
    res.ok = true; res.filled = area.count(); res.area = std::move(area);
    return res;
  }
 private:
  Mask cache_; uint64_t cacheVersion_ = ~0ull; int cacheGap_ = -1;
  int cacheW_ = 0, cacheH_ = 0;
};

}  // namespace celbrush
