// OpenToonz Web companion — pure project model (no DOM). Testable in Node.
let seq = 1;
export const uid = (p = 'id') => `${p}_${Date.now().toString(36)}_${(seq++).toString(36)}`;
export const clamp = (v, a, b) => Math.min(b, Math.max(a, v));

export function createProject({ name = 'Untitled', fps = 24, frameCount = 48, width = 1280, height = 720 } = {}) {
  const drawing = createDrawing('a_001');
  return {
    format: 'opentoonz-web', formatVersion: 1, name, fps, frameCount, width, height,
    columns: [
      { id: uid('col'), name: 'BG', type: 'level', visible: true, opacity: 1, cells: [] },
      { id: uid('col'), name: 'A', type: 'level', visible: true, opacity: 1,
        cells: [{ id: uid('cell'), start: 0, length: 12, label: drawing.label, drawingId: drawing.id }] },
      { id: uid('col'), name: 'Camera', type: 'camera', visible: true, opacity: 1,
        cells: [{ id: uid('cell'), start: 0, length: frameCount, label: 'cam_static', drawingId: null }] },
    ],
    drawings: { [drawing.id]: drawing },
    roto: { masks: [] },
  };
}
export function createDrawing(label) {
  return { id: uid('drw'), label, strokes: [], image: null }; // image: dataURL (video frame / import)
}
export function addColumn(p, name, type = 'level') {
  const c = { id: uid('col'), name: name || `Col ${p.columns.length + 1}`, type, visible: true, opacity: 1, cells: [] };
  p.columns.push(c); return c;
}
export function sortCells(col) { col.cells.sort((a, b) => a.start - b.start); return col; }
export function cellAt(col, frame) {
  return col.cells.find(c => frame >= c.start && frame < c.start + c.length) || null;
}
export function activeCells(p, frame) {
  return p.columns.map(col => ({ column: col, cell: cellAt(col, frame) })).filter(x => x.cell);
}
/** Add a cell; rejects overlap (returns null) so the xsheet stays well-formed. */
export function addCell(p, col, start, length, label, drawingId = null) {
  start = Math.max(0, start | 0); length = Math.max(1, length | 0);
  if (col.cells.some(c => start < c.start + c.length && c.start < start + length)) return null;
  const cell = { id: uid('cell'), start, length, label, drawingId };
  col.cells.push(cell); sortCells(col);
  p.frameCount = Math.max(p.frameCount, start + length);
  return cell;
}
/** New empty drawing + cell placed at `frame` (or first free slot >= frame). */
export function addDrawingCell(p, col, frame, length = 2) {
  const n = Object.keys(p.drawings).length + 1;
  const d = createDrawing(`${col.name.toLowerCase()}_${String(n).padStart(3, '0')}`);
  p.drawings[d.id] = d;
  let start = frame;
  while (cellAt(col, start)) start++;
  const cell = addCell(p, col, start, length, d.label, d.id);
  return { drawing: d, cell };
}
export function removeCell(col, cellId) {
  const i = col.cells.findIndex(c => c.id === cellId);
  if (i >= 0) col.cells.splice(i, 1);
  return i >= 0;
}
/** Resize a hold, clamped so it never overlaps the next cell. */
export function setCellLength(col, cell, length) {
  sortCells(col);
  const next = col.cells[col.cells.indexOf(cell) + 1];
  const max = next ? next.start - cell.start : Infinity;
  cell.length = clamp(length | 0, 1, Math.max(1, max));
  return cell.length;
}
/**
 * Re-time a column on 1s / 2s / 3s (or any step): cells keep their order and
 * drawings, each held `step` frames, laid out back-to-back from the first
 * cell's start. This is the classic exposure-sheet retiming operation.
 */
export function retimeColumn(p, col, step) {
  step = Math.max(1, step | 0); sortCells(col);
  let t = col.cells.length ? col.cells[0].start : 0;
  for (const c of col.cells) { c.start = t; c.length = step; t += step; }
  p.frameCount = Math.max(p.frameCount, t);
  return col;
}
/** Shift every cell at/after `frame` in a column by delta (insert/delete frames). */
export function shiftCells(col, frame, delta) {
  for (const c of col.cells) if (c.start >= frame) c.start = Math.max(0, c.start + delta);
  sortCells(col);
}
/**
 * Onion-skin plan for `frame`: neighbouring drawings in the same column,
 * previous tinted red, next tinted green, opacity falling off with distance.
 */
export function onionPlan(p, col, frame, before = 2, after = 2) {
  sortCells(col);
  const cur = cellAt(col, frame);
  const idx = cur ? col.cells.indexOf(cur)
    : col.cells.findIndex(c => c.start > frame);
  const out = [];
  for (let d = 1; d <= before; d++) {
    const c = col.cells[(idx < 0 ? col.cells.length : idx) - d];
    if (c?.drawingId) out.push({ cell: c, drawingId: c.drawingId, tint: '#e5484d', opacity: 0.45 / d, offset: -d });
  }
  const base = idx < 0 ? col.cells.length : idx;
  for (let d = 1; d <= after; d++) {
    const c = col.cells[base + d];
    if (c?.drawingId) out.push({ cell: c, drawingId: c.drawingId, tint: '#46a758', opacity: 0.45 / d, offset: d });
  }
  return out;
}
export function validateProject(p) {
  const errs = [];
  if (!p || typeof p !== 'object') return ['not an object'];
  if (!(p.fps > 0)) errs.push('fps must be > 0');
  if (!(p.frameCount > 0)) errs.push('frameCount must be > 0');
  if (!Array.isArray(p.columns)) errs.push('columns missing');
  for (const col of p.columns || []) {
    const cells = [...(col.cells || [])].sort((a, b) => a.start - b.start);
    for (let i = 0; i < cells.length; i++) {
      const c = cells[i];
      if (c.start < 0 || c.length < 1) errs.push(`${col.name}: bad cell ${c.label}`);
      if (i && cells[i - 1].start + cells[i - 1].length > c.start)
        errs.push(`${col.name}: overlapping cells at ${c.start}`);
    }
  }
  return errs;
}
// --- Rotoscoping masks: polygon keyframes, linearly interpolated ----------
export function createMask(name = 'Mask') {
  return { id: uid('mask'), name, keyframes: [] }; // {frame, points:[[x,y]..], closed}
}
export function setMaskKeyframe(mask, frame, points) {
  const kf = mask.keyframes.find(k => k.frame === frame);
  if (kf) kf.points = points.map(pt => [...pt]);
  else mask.keyframes.push({ frame, points: points.map(pt => [...pt]) });
  mask.keyframes.sort((a, b) => a.frame - b.frame);
  return mask;
}
/** Interpolated polygon at frame; holds ends, resamples if point counts differ. */
export function maskAtFrame(mask, frame) {
  const kfs = mask.keyframes;
  if (!kfs.length) return null;
  if (frame <= kfs[0].frame) return kfs[0].points.map(p => [...p]);
  if (frame >= kfs[kfs.length - 1].frame) return kfs[kfs.length - 1].points.map(p => [...p]);
  for (let i = 0; i < kfs.length - 1; i++) {
    const a = kfs[i], b = kfs[i + 1];
    if (frame >= a.frame && frame <= b.frame) {
      const t = (frame - a.frame) / Math.max(1, b.frame - a.frame);
      const n = Math.max(a.points.length, b.points.length);
      const pa = resamplePolygon(a.points, n), pb = resamplePolygon(b.points, n);
      return pa.map((pt, j) => [pt[0] + (pb[j][0] - pt[0]) * t, pt[1] + (pb[j][1] - pt[1]) * t]);
    }
  }
  return null;
}
export function resamplePolygon(points, n) {
  if (!points.length || points.length === n) return points.map(p => [...p]);
  const out = [];
  for (let i = 0; i < n; i++) {
    const f = (i / n) * points.length, i0 = Math.floor(f) % points.length, i1 = (i0 + 1) % points.length;
    const t = f - Math.floor(f);
    out.push([points[i0][0] + (points[i1][0] - points[i0][0]) * t,
              points[i0][1] + (points[i1][1] - points[i0][1]) * t]);
  }
  return out;
}
