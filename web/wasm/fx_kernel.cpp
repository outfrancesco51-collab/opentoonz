// OpenToonz Web — float/FX kernel, freestanding C++ for wasm32 (no libc/libm).
// Identical maths to js/fx.js: grain, halation, vignette, chromatic aberration
// over an RGBA8 buffer, computed in float. Build: wasm/build.sh
// Exports: fx_version, fx_reset, fx_alloc, fx_apply, memory.
// No libc/libc++ headers exist for bare wasm32, so use builtin types only.
using uint8_t = unsigned char;
using uint32_t = unsigned int;
using int32_t = int;
using size_t = decltype(sizeof(0));

namespace {
// Bump allocator over a static arena (BSS: costs no file size). 96 MiB covers
// a 4K RGBA frame (33 MiB) plus the scratch copy fx_apply needs.
constexpr size_t kArenaBytes = 96u << 20;
alignas(16) unsigned char g_arena[kArenaBytes];
size_t g_used = 0;
alignas(16) unsigned char g_scratch[kArenaBytes / 2];

float clamp255(float v) { return v < 0.f ? 0.f : v > 255.f ? 255.f : v; }
int imin(int a, int b) { return a < b ? a : b; }
int imax(int a, int b) { return a > b ? a : b; }

// Deterministic per-pixel hash noise, bit-identical to js/fx.js hashNoise().
float hashNoise(int x, int y, int seed) {
  // Unsigned (logical) shifts, matching JS >>> in fx.js hashNoise().
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u +
               (uint32_t)seed * 1442695041u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return (float)(h ^ (h >> 16)) / 4294967295.0f;
}
}  // namespace

extern "C" {

int fx_version() { return 1; }
void fx_reset() { g_used = 0; }
// Returns byte offset into linear memory (JS writes pixels there), 0 on OOM.
void* fx_alloc(size_t bytes) {
  bytes = (bytes + 15) & ~(size_t)15;
  if (g_used + bytes > kArenaBytes) return nullptr;
  void* p = g_arena + g_used;
  g_used += bytes;
  return p;
}
// In-place FX. Returns 0 ok, -1 if the frame exceeds the scratch buffer.
int fx_apply(uint8_t* data, int w, int h, float grain, float halation,
             float vignette, float chromatic, int frame) {
  const size_t bytes = (size_t)w * (size_t)h * 4;
  if (w <= 0 || h <= 0 || bytes > sizeof(g_scratch)) return -1;
  for (size_t i = 0; i < bytes; i++) g_scratch[i] = data[i];
  const uint8_t* src = g_scratch;
  const float cx = w * 0.5f, cy = h * 0.5f;
  const float maxD2 = cx * cx + cy * cy;
  const int shift = (int)(chromatic >= 0 ? chromatic + 0.5f : chromatic - 0.5f);

  auto brightAt = [&](int x, int y) -> float {
    const uint8_t* px = src + ((size_t)y * w + x) * 4;
    float lum = (px[0] * 0.299f + px[1] * 0.587f + px[2] * 0.114f) / 255.0f;
    float b = (lum - 0.7f) / 0.3f;
    return b > 0.f ? b : 0.f;
  };

  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      const size_t p = ((size_t)y * w + x) * 4;
      const int xr = imin(w - 1, imax(0, x + shift));
      const int xb = imin(w - 1, imax(0, x - shift));
      float r = src[((size_t)y * w + xr) * 4];
      float g = src[p + 1];
      float b = src[((size_t)y * w + xb) * 4 + 2];
      if (halation > 0.f) {  // 5-tap cross blur of the bright-pass, warm add
        float s = 0.f; int n = 0;
        for (int d = -4; d <= 4; d += 2) {
          s += brightAt(imin(w - 1, imax(0, x + d)), y);
          s += brightAt(x, imin(h - 1, imax(0, y + d)));
          n += 2;
        }
        const float halo = (s / (float)n) * halation;
        r += halo * 255.f; g += halo * 90.f; b += halo * 30.f;
      }
      if (vignette > 0.f) {
        const float dx = x - cx, dy = y - cy;
        const float d2 = (dx * dx + dy * dy) / maxD2;
        const float f = 1.0f - vignette * d2 * d2;
        r *= f; g *= f; b *= f;
      }
      if (grain > 0.f) {
        const float n = (hashNoise(x, y, frame) - 0.5f) * 2.0f * grain * 255.0f;
        r += n; g += n; b += n;
      }
      data[p] = (uint8_t)clamp255(r);
      data[p + 1] = (uint8_t)clamp255(g);
      data[p + 2] = (uint8_t)clamp255(b);
      data[p + 3] = src[p + 3];
    }
  }
  return 0;
}
}  // extern "C"
