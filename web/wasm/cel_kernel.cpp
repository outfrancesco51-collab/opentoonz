// WASM exports for CelBrush fill/threshold (same core as celbrush.h).
// Build: web/wasm/build_cel.sh (emcc or clang --target=wasm32).
#include "../../celbrush/include/celbrush.h"
#include <cstdint>
extern "C" {
// In-place threshold alpha plane to 1-bit mask.
void cel_threshold(uint8_t *alpha, int w, int h, int thr) {
  for (int i = 0; i < w * h; ++i) alpha[i] = alpha[i] >= thr ? 255 : 0;
}
// Fill from seed; writes area mask into out. Returns filled px, -1 on leak.
int cel_fill(const uint8_t *reference, uint8_t *out, int w, int h,
             int sx, int sy, int closeGap, int leakGuard) {
  celbrush::Mask ref(w, h);
  ref.px.assign(reference, reference + size_t(w) * h);
  celbrush::CelFill f;
  auto r = f.fill(ref, {{sx, sy}}, {closeGap, 1, leakGuard != 0, 256}, 1);
  if (!r.ok) return -1;
  std::copy(r.area.px.begin(), r.area.px.end(), out);
  return int(r.filled);
}
}  // extern "C"
