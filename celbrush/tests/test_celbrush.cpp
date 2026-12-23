#include "celbrush.h"
#include <chrono>
#include <cstdio>
using namespace celbrush;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
static Mask box(int w, int h, int gapAt = -1) {
  Mask m(w, h);
  for (int x = 10; x < w - 10; ++x) { m.at(x, 10) = 255; m.at(x, h - 11) = 255; }
  for (int y = 10; y < h - 10; ++y) { m.at(10, y) = 255; m.at(w - 11, y) = 255; }
  if (gapAt >= 0) for (int i = 0; i < 3; ++i) m.at(gapAt + i, 10) = 0; // 3px gap
  return m;
}
int main() {
  // 1-bit threshold: no halftone survives
  uint8_t alpha[] = {0, 100, 127, 128, 200, 255};
  auto t = threshold1bit(alpha, 6, 1);
  CHECK(t.isBinary() && t.count() == 3);
  // brush stroke is binary, pressure changes width, stabilizer smooths
  Mask m(200, 100); CelBrush b({6, 128, 0.4, 1.4, 0.15});
  b.begin({10, 50, 1}); b.moveTo(m, {100, 50, 1}); b.moveTo(m, {190, 50, 0.2});
  CHECK(m.isBinary() && m.count() > 500);
  CHECK(b.radius(1) > b.radius(0.2));
  // closed box fill, reference layer barrier
  CelFill f; auto r = f.fill(box(120, 80), {{60, 40}}, {0, 0, true, 256}, 1);
  CHECK(r.ok && !r.leaked && r.filled == size_t(98 * 58));
  // 3px gap: leaks without close-gap, sealed with closeGap=2
  auto leak = f.fill(box(120, 80, 60), {{60, 40}}, {0, 0, true, 256}, 2);
  CHECK(!leak.ok && leak.leaked && leak.filled == 0);  // rollback
  auto sealed = f.fill(box(120, 80, 60), {{60, 40}}, {2, 0, true, 256}, 3);
  CHECK(sealed.ok && sealed.filled > 4000);
  // multi-area seeds
  Mask two = box(200, 80);
  for (int y = 10; y < 70; ++y) two.at(100, y) = 255;
  auto multi = f.fill(two, {{50, 40}, {150, 40}}, {0, 0, true, 256}, 4);
  CHECK(multi.ok && multi.filled == size_t(89 * 58 + 88 * 58));
  // benchmark 1920x1080
  Mask big = box(1920, 1080);
  auto t0 = std::chrono::steady_clock::now();
  auto br = f.fill(big, {{960, 540}}, {2, 1, true, 256}, 5);
  double ms = std::chrono::duration<double, std::milli>(
                  std::chrono::steady_clock::now() - t0).count();
  std::printf("fill 1920x1080: %zu px in %.1f ms\n", br.filled, ms);
  CHECK(br.ok && ms < 500);
  std::printf(fails ? "FAILURES %d\n" : "ALL PASS\n", fails);
  return fails != 0;
}
