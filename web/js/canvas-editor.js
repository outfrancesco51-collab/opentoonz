// Canvas drawing editor: vector strokes (pressure-aware), onion skin,
// rotoscope polygon overlay. Rendering is a pure function of the model so
// export/playback reuse exactly what the editor shows.
import { onionPlan, cellAt, maskAtFrame } from './model.js';
import { CelBrush, CelFill, threshold1bit } from './celbrush.js';

const imageCache = new Map();
export function loadImage(src) {
  if (!imageCache.has(src)) {
    const img = new Image();
    img.src = src;
    imageCache.set(src, img);
  }
  return imageCache.get(src);
}
export function drawStrokes(ctx, drawing, { tint = null, opacity = 1 } = {}) {
  if (!drawing) return;
  ctx.save();
  ctx.globalAlpha = opacity;
  if (drawing.image?.startsWith('data:')) {
    const img = loadImage(drawing.image);
    if (img.complete && img.naturalWidth) ctx.drawImage(img, 0, 0, ctx.canvas.width, ctx.canvas.height);
  }
  for (const s of drawing.strokes) {
    if (s.cel) { drawCelStroke(ctx, s, tint, opacity); continue; }
    ctx.save();
    ctx.globalCompositeOperation = s.erase ? 'destination-out' : 'source-over';
    ctx.strokeStyle = tint || s.color;
    ctx.lineCap = ctx.lineJoin = 'round';
    const pts = s.points;
    if (pts.length === 1) {
      ctx.fillStyle = tint || s.color;
      ctx.beginPath(); ctx.arc(pts[0][0], pts[0][1], (s.size * (pts[0][2] || 1)) / 2, 0, 7); ctx.fill();
    }
    for (let i = 1; i < pts.length; i++) {
      ctx.lineWidth = Math.max(0.5, s.size * ((pts[i][2] || 1) + (pts[i - 1][2] || 1)) / 2);
      ctx.beginPath(); ctx.moveTo(pts[i - 1][0], pts[i - 1][1]); ctx.lineTo(pts[i][0], pts[i][1]); ctx.stroke();
    }
    ctx.restore();
  }
  ctx.restore();
}
const _celCache = new WeakMap();
export function drawCelStroke(ctx, s, tint = null, opacity = 1) {
  const w = ctx.canvas.width, h = ctx.canvas.height;
  let c = _celCache.get(s);
  if (!c || c.n !== s.points.length || c.w !== w) {
    const mask = new Uint8Array(w * h);
    const brush = new CelBrush({ size: s.size, threshold: s.threshold ?? 128,
                                 stabilizer: s.stabilizer ?? 0.35 });
    s.points.forEach(([x, y, p], i) =>
      i ? brush.moveTo(mask, w, h, x, y, p || 1) : (brush.begin(x, y, p || 1),
          brush.stamp(mask, w, h, x, y, p || 1)));
    const lp = s.points[s.points.length - 1];
    if (lp) brush.end(mask, w, h, lp[0], lp[1], lp[2] || 1);
    const off = document.createElement('canvas'); off.width = w; off.height = h;
    const octx = off.getContext('2d'), img = octx.createImageData(w, h);
    const col = tint || s.color;
    const rgb = [1, 3, 5].map(i => parseInt(col.slice(i, i + 2), 16) || 0);
    for (let i = 0; i < mask.length; i++) if (mask[i]) {
      img.data[i * 4] = rgb[0]; img.data[i * 4 + 1] = rgb[1];
      img.data[i * 4 + 2] = rgb[2]; img.data[i * 4 + 3] = 255; // binary alpha
    }
    octx.putImageData(img, 0, 0);
    c = { n: s.points.length, w, off }; _celCache.set(s, c);
  }
  ctx.save(); ctx.globalAlpha = opacity; ctx.imageSmoothingEnabled = false;
  ctx.drawImage(c.off, 0, 0); ctx.restore();
}
/** Composite one frame: visible columns bottom-to-top, optional onion + roto. */
export function renderFrame(ctx, project, frame, {
  onion = false, onionBefore = 2, onionAfter = 2, activeColumn = null,
  roto = false, background = '#ffffff', onlyColumn = null,
} = {}) {
  const { width: w, height: h } = ctx.canvas;
  ctx.save();
  ctx.globalCompositeOperation = 'source-over';
  ctx.fillStyle = background; ctx.fillRect(0, 0, w, h);
  const cols = onlyColumn ? [onlyColumn] : project.columns.filter(c => c.visible && c.type === 'level');
  for (const col of cols) {
    if (onion && col === activeColumn)
      for (const o of onionPlan(project, col, frame, onionBefore, onionAfter))
        drawStrokes(ctx, project.drawings[o.drawingId], { tint: o.tint, opacity: o.opacity });
    const cell = cellAt(col, frame);
    if (cell?.drawingId)
      drawStrokes(ctx, project.drawings[cell.drawingId], { opacity: col.opacity });
  }
  if (roto) for (const mask of project.roto.masks) {
    const pts = maskAtFrame(mask, frame);
    if (!pts?.length) continue;
    ctx.strokeStyle = '#ffb224'; ctx.lineWidth = 2; ctx.setLineDash([6, 4]);
    ctx.beginPath();
    pts.forEach(([x, y], i) => i ? ctx.lineTo(x, y) : ctx.moveTo(x, y));
    ctx.closePath(); ctx.stroke(); ctx.setLineDash([]);
    ctx.fillStyle = '#ffb224';
    for (const [x, y] of pts) { ctx.beginPath(); ctx.arc(x, y, 4, 0, 7); ctx.fill(); }
  }
  ctx.restore();
}

export class CanvasEditor {
  constructor(canvas, { onChange, getState }) {
    this.canvas = canvas; this.ctx = canvas.getContext('2d');
    this.onChange = onChange; this.getState = getState;
    this.tool = 'brush'; this.color = '#1a1a2e'; this.size = 4;
    this.celThreshold = 128; this.celStabilizer = 0.35; this.celGap = 2; this.celLeak = true; this._fill = new CelFill(); this._refVersion = 0;
    this.drawingStroke = null; this.undoStack = []; this.redoStack = [];
    canvas.style.touchAction = 'none';
    canvas.addEventListener('pointerdown', e => this.down(e));
    canvas.addEventListener('pointermove', e => this.move(e));
    canvas.addEventListener('pointerup', e => this.up(e));
    canvas.addEventListener('pointercancel', e => this.up(e));
  }
  pos(e) {
    const r = this.canvas.getBoundingClientRect();
    return [(e.clientX - r.left) * this.canvas.width / r.width,
            (e.clientY - r.top) * this.canvas.height / r.height,
            e.pressure > 0 ? 0.3 + e.pressure : 1];
  }
  down(e) {
    const { drawing, rotoEdit, onRotoPoint } = this.getState();
    const [x, y, p] = this.pos(e);
    if (rotoEdit) { onRotoPoint?.([x, y]); return; }
    if (!drawing) return;
    this.canvas.setPointerCapture(e.pointerId);
    this.snapshot(drawing);
    if (this.tool === 'celfill') { this.celFillAt(drawing, x, y); this.onChange(true); return; }
    this.drawingStroke = { color: this.color, size: this.size, erase: this.tool === 'eraser', cel: this.tool === 'celbrush', threshold: this.celThreshold, stabilizer: this.celStabilizer, points: [[x, y, p]] };
    drawing.strokes.push(this.drawingStroke);
    this.onChange(false);
  }
  celFillAt(drawing, x, y) {
    const w = this.canvas.width, h = this.canvas.height;
    const off = document.createElement('canvas'); off.width = w; off.height = h;
    const octx = off.getContext('2d');
    drawStrokes(octx, drawing, {});
    const data = octx.getImageData(0, 0, w, h).data;
    const alpha = new Uint8Array(w * h);
    for (let i = 0; i < alpha.length; i++) alpha[i] = data[i * 4 + 3];
    const reference = threshold1bit(alpha, w, h, this.celThreshold);
    const res = this._fill.fill(reference, w, h, [[Math.floor(x), Math.floor(y)]],
      { closeGap: this.celGap, areaScaling: 1, leakGuard: this.celLeak },
      ++this._refVersion);
    this.lastFill = res;
    if (!res.ok) return; // leak guard rollback: nothing painted
    const img = octx.createImageData(w, h);
    const rgb = [1, 3, 5].map(i => parseInt(this.color.slice(i, i + 2), 16) || 0);
    for (let i = 0; i < res.area.length; i++) if (res.area[i]) {
      img.data[i * 4] = rgb[0]; img.data[i * 4 + 1] = rgb[1];
      img.data[i * 4 + 2] = rgb[2]; img.data[i * 4 + 3] = 255;
    }
    const fillCanvas = document.createElement('canvas');
    fillCanvas.width = w; fillCanvas.height = h;
    fillCanvas.getContext('2d').putImageData(img, 0, 0);
    // colour plane under lineart: bake into drawing.image, strokes stay on top
    const base = document.createElement('canvas'); base.width = w; base.height = h;
    const bctx = base.getContext('2d');
    if (drawing.image?.startsWith('data:')) {
      const prev = loadImage(drawing.image);
      if (prev.complete && prev.naturalWidth) bctx.drawImage(prev, 0, 0, w, h);
    }
    bctx.drawImage(fillCanvas, 0, 0);
    drawing.image = base.toDataURL('image/png');
  }
  move(e) {
    if (!this.drawingStroke) return;
    const pts = e.getCoalescedEvents ? e.getCoalescedEvents() : [e];
    for (const ev of pts) this.drawingStroke.points.push(this.pos(ev));
    this.onChange(false);
  }
  up() {
    if (!this.drawingStroke) return;
    this.drawingStroke = null;
    this.onChange(true); // commit
  }
  snapshot(drawing) {
    this.undoStack.push({ id: drawing.id, strokes: JSON.stringify(drawing.strokes) });
    if (this.undoStack.length > 100) this.undoStack.shift();
    this.redoStack = [];
  }
  undo(project) {
    const s = this.undoStack.pop(); if (!s) return;
    const d = project.drawings[s.id]; if (!d) return;
    this.redoStack.push({ id: s.id, strokes: JSON.stringify(d.strokes) });
    d.strokes = JSON.parse(s.strokes); this.onChange(true);
  }
  redo(project) {
    const s = this.redoStack.pop(); if (!s) return;
    const d = project.drawings[s.id]; if (!d) return;
    this.undoStack.push({ id: s.id, strokes: JSON.stringify(d.strokes) });
    d.strokes = JSON.parse(s.strokes); this.onChange(true);
  }
}
