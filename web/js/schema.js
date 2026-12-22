// Godot JSON xsheet schema v1 import/export.
// Contract (plugins/godot/README.md): {schemaVersion:1, fps, frameCount,
// columns:[{name,type,cells:[{start,length,label,texture?}]}]}, frames 0-based,
// a cell covers start..start+length-1, gaps allowed, unknown fields ignored.
// We exploit "unknown fields ignored" to embed a lossless `opentoonzWeb`
// extension (vector strokes, roto masks); Godot players simply skip it.
import { createProject, createDrawing, uid, validateProject } from './model.js';

export function toGodotV1(p, { embedDrawings = true } = {}) {
  const out = {
    schemaVersion: 1, fps: p.fps, frameCount: p.frameCount,
    columns: p.columns.map(col => ({
      name: col.name, type: col.type,
      cells: [...col.cells].sort((a, b) => a.start - b.start).map(c => {
        const cell = { start: c.start, length: c.length, label: c.label };
        const d = c.drawingId && p.drawings[c.drawingId];
        if (d?.image && !d.image.startsWith('data:')) cell.texture = d.image;
        return cell;
      }),
    })),
  };
  if (embedDrawings) {
    out.opentoonzWeb = {
      formatVersion: 1, name: p.name, width: p.width, height: p.height,
      columnsMeta: p.columns.map(c => ({ visible: c.visible, opacity: c.opacity })),
      drawings: p.drawings, roto: p.roto,
      cellDrawingIds: p.columns.map(col => col.cells.map(c => c.drawingId)),
    };
  }
  return out;
}

export function fromGodotV1(json) {
  if (!json || json.schemaVersion !== 1) throw new Error('schemaVersion must be 1');
  if (!(json.fps > 0) || !(json.frameCount > 0) || !Array.isArray(json.columns))
    throw new Error('fps/frameCount/columns missing or invalid');
  const ext = json.opentoonzWeb;
  const p = createProject({
    name: ext?.name || 'Imported xsheet', fps: json.fps,
    frameCount: json.frameCount, width: ext?.width || 1280, height: ext?.height || 720,
  });
  p.columns = []; p.drawings = ext?.drawings || {}; p.roto = ext?.roto || { masks: [] };
  json.columns.forEach((col, ci) => {
    const column = {
      id: uid('col'), name: String(col.name ?? `Col ${ci + 1}`),
      type: String(col.type ?? 'level'),
      visible: ext?.columnsMeta?.[ci]?.visible !== false,
      opacity: ext?.columnsMeta?.[ci]?.opacity ?? 1, cells: [],
    };
    (col.cells || []).forEach((c, i) => {
      let drawingId = ext?.cellDrawingIds?.[ci]?.[i] || null;
      if (!drawingId && column.type === 'level') {
        // Plain Godot file (no extension): materialise an empty drawing per
        // distinct label so it is immediately drawable; texture kept as ref.
        const existing = Object.values(p.drawings).find(d => d.label === c.label);
        if (existing) drawingId = existing.id;
        else {
          const d = createDrawing(String(c.label ?? `drawing_${i + 1}`));
          if (c.texture || c.path) d.image = c.texture || c.path;
          p.drawings[d.id] = d; drawingId = d.id;
        }
      }
      column.cells.push({
        id: uid('cell'), start: Math.max(0, c.start | 0),
        length: Math.max(1, c.length | 0), label: String(c.label ?? ''),
        drawingId,
      });
    });
    column.cells.sort((a, b) => a.start - b.start);
    p.columns.push(column);
  });
  const errs = validateProject(p);
  if (errs.length) throw new Error('invalid xsheet: ' + errs.join('; '));
  return p;
}
