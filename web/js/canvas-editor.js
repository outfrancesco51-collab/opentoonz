// Canvas drawing editor: vector strokes (pressure-aware), onion skin,
// rotoscope polygon overlay. Rendering is a pure function of the model so
// export/playback reuse exactly what the editor shows.
import { onionPlan, cellAt, maskAtFrame } from './model.js';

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
    this.drawingStroke = { color: this.color, size: this.size, erase: this.tool === 'eraser', points: [[x, y, p]] };
    drawing.strokes.push(this.drawingStroke);
    this.onChange(false);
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
