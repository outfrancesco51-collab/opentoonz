// Film FX over RGBA pixels: grain, halation, vignette, chromatic aberration.
// Pure JS implementation (worker + fallback). The C++ WebAssembly kernel in
// ../wasm/fx_kernel.cpp implements the identical maths; keep them in sync.
const clamp255 = v => v < 0 ? 0 : v > 255 ? 255 : v;
// Deterministic per-pixel hash noise (same in C++), so grain is stable per frame seed.
export function hashNoise(x, y, seed) {
  let h = (x * 374761393 + y * 668265263 + seed * 1442695041) | 0;
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967295; // 0..1
}
/**
 * Apply FX in place to a Uint8ClampedArray RGBA buffer.
 * opts: grain 0..1, halation 0..1, vignette 0..1, chromatic px, frame seed.
 */
export function applyFX(data, w, h, { grain = 0, halation = 0, vignette = 0, chromatic = 0, frame = 0 } = {}) {
  const src = new Uint8ClampedArray(data); // copy: chromatic/halation read neighbours
  const cx = w / 2, cy = h / 2, maxD2 = cx * cx + cy * cy;
  const shift = Math.round(chromatic);
  // Halation: blurred bright-pass. Cheap 5-tap cross blur of luminance>0.7,
  // added back warm (red/orange) like film halation around highlights.
  const bright = halation > 0 ? new Float32Array(w * h) : null;
  if (bright) for (let i = 0, p = 0; i < w * h; i++, p += 4) {
    const lum = (src[p] * 0.299 + src[p + 1] * 0.587 + src[p + 2] * 0.114) / 255;
    bright[i] = Math.max(0, lum - 0.7) / 0.3;
  }
  const blurAt = (x, y) => {
    const r = 4; let s = 0, n = 0;
    for (let d = -r; d <= r; d += 2) {
      const x1 = Math.min(w - 1, Math.max(0, x + d)), y1 = Math.min(h - 1, Math.max(0, y + d));
      s += bright[y * w + x1] + bright[y1 * w + x]; n += 2;
    }
    return s / n;
  };
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const p = (y * w + x) * 4;
    const xr = Math.min(w - 1, Math.max(0, x + shift)), xb = Math.min(w - 1, Math.max(0, x - shift));
    let r = src[(y * w + xr) * 4], g = src[p + 1], b = src[(y * w + xb) * 4 + 2];
    if (bright) {
      const halo = blurAt(x, y) * halation;
      r += halo * 255; g += halo * 90; b += halo * 30;
    }
    if (vignette > 0) {
      const d2 = ((x - cx) ** 2 + (y - cy) ** 2) / maxD2; // 0 centre .. 1 corner
      const f = 1 - vignette * d2 * d2;
      r *= f; g *= f; b *= f;
    }
    if (grain > 0) {
      const n = (hashNoise(x, y, frame) - 0.5) * 2 * grain * 255;
      r += n; g += n; b += n;
    }
    data[p] = clamp255(r); data[p + 1] = clamp255(g); data[p + 2] = clamp255(b);
    data[p + 3] = src[p + 3];
  }
  return data;
}
