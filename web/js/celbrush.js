// CelBrush web: 1-bit cel brush + PaintMan/CSP-style fill (same algorithms
// as celbrush/include/celbrush.h). Binary masks only: 0 or 255, no AA fringe.
export function threshold1bit(alpha, w, h, thr = 128) {
  const m = new Uint8Array(w * h);
  for (let i = 0; i < m.length; i++) m[i] = alpha[i] >= thr ? 255 : 0;
  return m;
}
export class CelBrush {
  constructor({ size = 4, threshold = 128, stabilizer = 0.35,
                pressureGamma = 1.4, minSizeRatio = 0.15 } = {}) {
    Object.assign(this, { size, threshold, stabilizer, pressureGamma, minSizeRatio });
    this.started = false;
  }
  radius(p) {
    const pr = Math.pow(Math.min(1, Math.max(0, p)), this.pressureGamma);
    return Math.max(0.5, this.size / 2 * (this.minSizeRatio + (1 - this.minSizeRatio) * pr));
  }
  stamp(mask, w, h, x, y, pressure = 1) {
    const r = this.radius(pressure); let inked = 0;
    for (let yy = Math.floor(y - r - 1); yy <= Math.ceil(y + r + 1); yy++)
      for (let xx = Math.floor(x - r - 1); xx <= Math.ceil(x + r + 1); xx++) {
        if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
        const d = Math.hypot(xx + 0.5 - x, yy + 0.5 - y);
        const cov = Math.min(1, Math.max(0, r + 0.5 - d)) * 255;
        const i = yy * w + xx;
        if (cov >= this.threshold && !mask[i]) { mask[i] = 255; inked++; }
      }
    return inked;
  }
  begin(x, y, p = 1) { this.last = this.smooth = { x, y, p }; this.started = true; }
  moveTo(mask, w, h, x, y, p = 1) {
    if (!this.started) { this.begin(x, y, p); return this.stamp(mask, w, h, x, y, p); }
    const a = 1 - Math.min(0.95, Math.max(0, this.stabilizer));
    this.smooth = { x: this.smooth.x + (x - this.smooth.x) * a,
                    y: this.smooth.y + (y - this.smooth.y) * a, p };
    const dx = this.smooth.x - this.last.x, dy = this.smooth.y - this.last.y;
    const n = Math.max(1, Math.ceil(Math.hypot(dx, dy) / Math.max(0.5, this.radius(p) / 2)));
    let inked = 0;
    for (let i = 1; i <= n; i++) {
      const t = i / n;
      inked += this.stamp(mask, w, h, this.last.x + dx * t, this.last.y + dy * t,
                          this.last.p + (p - this.last.p) * t);
    }
    this.last = this.smooth; return inked;
  }
  end(mask,w,h,x,y,p=1){ const s=this.stabilizer; this.stabilizer=0; const n=this.moveTo(mask,w,h,x,y,p); this.stabilizer=s; this.started=false; return n; }
}
export function dilate(mask, w, h, r) {
  if (r <= 0) return mask.slice();
  const tmp = new Uint8Array(w * h), out = new Uint8Array(w * h);
  for (let y = 0; y < h; y++) {
    let run = -1e9;
    for (let x = 0; x < w; x++) { if (mask[y * w + x]) run = x; if (x - run <= r) tmp[y * w + x] = 255; }
    run = 1e9;
    for (let x = w - 1; x >= 0; x--) { if (mask[y * w + x]) run = x; if (run - x <= r) tmp[y * w + x] = 255; }
  }
  for (let x = 0; x < w; x++) {
    let run = -1e9;
    for (let y = 0; y < h; y++) { if (tmp[y * w + x]) run = y; if (y - run <= r) out[y * w + x] = 255; }
    run = 1e9;
    for (let y = h - 1; y >= 0; y--) { if (tmp[y * w + x]) run = y; if (run - y <= r) out[y * w + x] = 255; }
  }
  return out;
}
// Reference-layer fill: barrier = line mask, colour separate. Scanline spans,
// multi-seed, close-gap dilation cache, leak guard with rollback.
export class CelFill {
  fill(reference, w, h, seeds, { closeGap = 2, areaScaling = 1, leakGuard = true, tile = 256 } = {}, refVersion = 0) {
    let barrier = reference;
    if (closeGap > 0) {
      if (this._v !== refVersion || this._g !== closeGap || this._w !== w || this._h !== h) {
        this._cache = dilate(reference, w, h, closeGap);
        this._v = refVersion; this._g = closeGap; this._w = w; this._h = h;
      }
      barrier = this._cache;
    }
    const area = new Uint8Array(w * h), stack = [];
    for (const [x, y] of seeds)
      if (x >= 0 && y >= 0 && x < w && y < h && !barrier[y * w + x]) stack.push([x, y]);
    let leaked = false;
    while (stack.length) {
      const [sx, sy] = stack.pop();
      if (area[sy * w + sx] || barrier[sy * w + sx]) continue;
      let x0 = sx, x1 = sx;
      while (x0 > 0 && !barrier[sy * w + x0 - 1] && !area[sy * w + x0 - 1]) x0--;
      while (x1 + 1 < w && !barrier[sy * w + x1 + 1] && !area[sy * w + x1 + 1]) x1++;
      for (let x = x0; x <= x1; x++) area[sy * w + x] = 255;
      if (x0 === 0 || x1 === w - 1 || sy === 0 || sy === h - 1) leaked = true;
      for (const dy of [-1, 1]) {
        const ny = sy + dy; if (ny < 0 || ny >= h) continue;
        let x = x0;
        while (x <= x1) {
          if (!barrier[ny * w + x] && !area[ny * w + x]) {
            stack.push([x, ny]);
            const end = Math.min(x1, x + tile);
            while (x <= end && !barrier[ny * w + x] && !area[ny * w + x]) x++;
          } else x++;
        }
      }
    }
    if (leaked && leakGuard) return { ok: false, leaked, filled: 0, area: new Uint8Array(0) };
    let out = area;
    if (areaScaling > 0) out = dilate(area, w, h, areaScaling); // grow under line
    let filled = 0; for (const v of out) filled += v !== 0;
    return { ok: true, leaked, filled, area: out };
  }
}
