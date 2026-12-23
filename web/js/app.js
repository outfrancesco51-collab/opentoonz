// OpenToonz Next — Web companion app wiring.
import {
  createProject, createDrawing, addColumn, addDrawingCell, cellAt, retimeColumn,
  setCellLength, removeCell, createMask, setMaskKeyframe, clamp,
} from './model.js';
import { fromGodotV1 } from './schema.js';
import { saveProject, loadProject } from './storage.js';
import { CanvasEditor, renderFrame } from './canvas-editor.js';
import { Timeline } from './timeline.js';
import { loadVideoFile, extractFrames } from './video.js';
import { WorkerClient } from './worker-client.js';

const $ = id => document.getElementById(id);
const canvas = $('canvas'), ctx = canvas.getContext('2d');
const worker = new WorkerClient();

let project = createProject({});
let frame = 0, activeCol = 1, playing = false, playStart = 0, playFrame0 = 0;
let rotoPoints = [], fxImage = null; // fxImage: ImageData overlay until frame changes

const status = msg => { $('status').textContent = msg; };
const col = () => project.columns[activeCol];
const currentCell = () => col() && cellAt(col(), frame);
const currentDrawing = () => {
  const c = currentCell();
  return c?.drawingId ? project.drawings[c.drawingId] : null;
};

const editor = new CanvasEditor(canvas, {
  getState: () => ({
    drawing: currentDrawing(),
    rotoEdit: editor.tool === 'roto',
    onRotoPoint: pt => { rotoPoints.push(pt); refresh(); },
  }),
  onChange: () => refresh(false),
});
const timeline = new Timeline($('timeline'), {
  onSelect: (f, c) => { frame = f; activeCol = c; fxImage = null; refresh(); },
  onCellMenu: (c, cellId) => { activeCol = c; status('Cell selected — use Hold +/− or Delete cell.'); refresh(); },
});

function refresh(rerenderTimeline = true) {
  canvas.width = project.width; canvas.height = project.height;
  renderFrame(ctx, project, frame, {
    onion: $('onion').checked && !playing,
    onionBefore: +$('onionBefore').value, onionAfter: +$('onionAfter').value,
    activeColumn: col(), roto: true,
  });
  if (rotoPoints.length) { // in-progress roto polygon
    ctx.strokeStyle = '#ffb224'; ctx.lineWidth = 2; ctx.beginPath();
    rotoPoints.forEach(([x, y], i) => i ? ctx.lineTo(x, y) : ctx.moveTo(x, y));
    ctx.stroke();
    ctx.fillStyle = '#ffb224';
    for (const [x, y] of rotoPoints) { ctx.beginPath(); ctx.arc(x, y, 4, 0, 7); ctx.fill(); }
  }
  if (fxImage) ctx.putImageData(fxImage, 0, 0);
  $('frameNum').value = frame + 1;
  $('frameTotal').textContent = project.frameCount;
  $('scrub').max = project.frameCount - 1; $('scrub').value = frame;
  $('fps').value = project.fps;
  if ($('projName').value !== project.name) $('projName').value = project.name;
  const masks = project.roto.masks;
  $('rotoInfo').textContent = masks.length
    ? masks.map(m => `${m.name}: keyframes @ ${m.keyframes.map(k => k.frame + 1).join(', ') || '—'}`).join(' · ')
    : 'No masks yet.';
  if (rerenderTimeline) timeline.render(project, frame, activeCol);
}
function setFrame(f) {
  frame = clamp(f, 0, project.frameCount - 1); fxImage = null; refresh();
}

// --- transport --------------------------------------------------------------
function tick(now) {
  if (!playing) return;
  const elapsed = (now - playStart) / 1000;
  let f = playFrame0 + Math.floor(elapsed * project.fps);
  if (f >= project.frameCount) {
    if ($('loop').checked) { playStart = now; playFrame0 = 0; f = 0; }
    else { stop(); setFrame(project.frameCount - 1); return; }
  }
  if (f !== frame) { frame = f; fxImage = null; refresh(); }
  requestAnimationFrame(tick);
}
function play() {
  playing = true; playStart = performance.now(); playFrame0 = frame;
  $('btnPlay').textContent = '⏸ Pause'; requestAnimationFrame(tick);
}
function stop() { playing = false; $('btnPlay').textContent = '▶ Play'; refresh(); }
$('btnPlay').onclick = () => playing ? stop() : play();
$('btnPrev').onclick = () => setFrame(frame - 1);
$('btnNext').onclick = () => setFrame(frame + 1);
$('scrub').oninput = e => setFrame(+e.target.value);
$('frameNum').onchange = e => setFrame(+e.target.value - 1);
$('fps').onchange = e => { project.fps = clamp(+e.target.value || 24, 1, 60); refresh(); };
document.addEventListener('keydown', e => {
  if (e.target.matches('input,textarea')) return;
  if (e.code === 'Space') { e.preventDefault(); playing ? stop() : play(); }
  if (e.key === 'ArrowLeft') setFrame(frame - 1);
  if (e.key === 'ArrowRight') setFrame(frame + 1);
  if ((e.ctrlKey || e.metaKey) && e.key === 'z') editor.undo(project);
  if ((e.ctrlKey || e.metaKey) && (e.key === 'y' || (e.shiftKey && e.key === 'Z'))) editor.redo(project);
});

// --- tools ------------------------------------------------------------------
document.querySelectorAll('[data-tool]').forEach(b => b.onclick = () => {
  editor.tool = b.dataset.tool;
  document.querySelectorAll('[data-tool]').forEach(x => x.classList.toggle('active', x === b));
  status(editor.tool === 'roto' ? 'Roto: click polygon points, then “Set keyframe”.'
    : currentDrawing() ? '' : 'No drawing on this frame/column — “+ Drawing” first.');
});
$('color').oninput = e => editor.color = e.target.value;
$('size').oninput = e => { editor.size = +e.target.value; $('sizeVal').textContent = e.target.value; };
$('btnUndo').onclick = () => editor.undo(project);
$('btnRedo').onclick = () => editor.redo(project);
['onion', 'onionBefore', 'onionAfter'].forEach(id => $(id).onchange = () => refresh(false));
document.querySelectorAll('[data-retime]').forEach(b => b.onclick = () => {
  retimeColumn(project, col(), +b.dataset.retime);
  status(`Column ${col().name} re-timed on ${b.dataset.retime}s.`);
  refresh();
});
$('btnAddDrawing').onclick = () => {
  const { cell } = addDrawingCell(project, col(), frame, 2);
  if (cell) { frame = cell.start; status(`Drawing ${cell.label} @ frame ${frame + 1} (hold 2).`); }
  refresh();
};
$('btnAddColumn').onclick = () => {
  const c = addColumn(project);
  activeCol = project.columns.length - 1;
  status(`Column ${c.name} added.`); refresh();
};
$('btnHoldPlus').onclick = () => { const c = currentCell(); if (c) setCellLength(col(), c, c.length + 1); refresh(); };
$('btnHoldMinus').onclick = () => { const c = currentCell(); if (c) setCellLength(col(), c, c.length - 1); refresh(); };
$('btnDelCell').onclick = () => { const c = currentCell(); if (c) removeCell(col(), c.id); refresh(); };
$('projName').onchange = e => project.name = e.target.value;

// --- rotoscoping ------------------------------------------------------------
$('btnRotoKey').onclick = () => {
  if (rotoPoints.length < 3) { status('Roto mask needs at least 3 points.'); return; }
  if (!project.roto.masks.length) project.roto.masks.push(createMask('Mask 1'));
  setMaskKeyframe(project.roto.masks[0], frame, rotoPoints);
  status(`Roto keyframe set @ frame ${frame + 1} (${rotoPoints.length} points). Move to another frame, click the new shape, keyframe again — in-between frames interpolate.`);
  rotoPoints = []; refresh();
};
$('btnRotoClear').onclick = () => { rotoPoints = []; refresh(); };

// --- FX + PNG export (worker) ----------------------------------------------
const fxOpts = () => ({
  grain: $('fxGrain').value / 100, halation: $('fxHalation').value / 100,
  vignette: $('fxVignette').value / 100, chromatic: +$('fxChromatic').value, frame,
});
async function applyFxToCanvas() {
  renderFrame(ctx, project, frame, {}); // clean composite, no onion/roto
  const img = ctx.getImageData(0, 0, canvas.width, canvas.height);
  const t0 = performance.now();
  const { data, engine } = await worker.fx(img, fxOpts());
  fxImage = new ImageData(data, canvas.width, canvas.height);
  $('fxEngine').textContent = engine;
  status(`FX applied via ${engine} in ${Math.round(performance.now() - t0)} ms (worker).`);
  refresh(false);
}
$('btnFxPreview').onclick = () => applyFxToCanvas().catch(e => status('FX error: ' + e.message));
$('btnPng').onclick = async () => {
  await applyFxToCanvas();
  canvas.toBlob(b => download(b, `${project.name}_f${String(frame + 1).padStart(4, '0')}.png`), 'image/png');
};
function download(blob, filename) {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob); a.download = filename; a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 4000);
}

// --- import / export / storage ---------------------------------------------
$('btnNew').onclick = () => { project = createProject({}); frame = 0; activeCol = 1; refresh(); };
$('btnImport').onclick = () => $('fileImport').click();
$('fileImport').onchange = async e => {
  const file = e.target.files[0]; if (!file) return;
  try {
    project = fromGodotV1(JSON.parse(await file.text()));
    frame = 0; activeCol = Math.min(1, project.columns.length - 1);
    status(`Imported ${file.name}: ${project.columns.length} columns, ${project.frameCount} frames @ ${project.fps} fps.`);
  } catch (err) { status('Import failed: ' + err.message); }
  refresh();
};
$('btnExportGodot').onclick = async () => {
  const { json } = await worker.call('export-godot', { project, opts: { embedDrawings: true } });
  download(new Blob([json], { type: 'application/json' }), `${project.name}.godot.json`);
  status('Exported Godot schema v1 JSON (drawings embedded in opentoonzWeb extension; Godot ignores it).');
};
$('btnSave').onclick = async () => {
  try {
    const { backend, manifest } = await saveProject(project.name, project,
      (done, total) => status(`Saving to ${'storage'}… chunk ${done}/${total}`));
    status(`Saved “${project.name}” to ${backend}: ${(manifest.totalSize / 1048576).toFixed(2)} MiB in ${manifest.chunks.length} × 1 MiB chunk(s), checksum ${manifest.checksum}.`);
  } catch (err) { status('Save failed: ' + err.message); }
};
$('btnLoad').onclick = async () => {
  try {
    const { manifest, project: loaded } = await loadProject(project.name,
      (done, total) => status(`Loading… chunk ${done}/${total}`));
    project = loaded; frame = 0; activeCol = Math.min(1, project.columns.length - 1);
    status(`Loaded “${manifest.name}” (${manifest.chunks.length} chunks, checksum verified).`);
  } catch (err) { status('Load failed: ' + err.message); }
  refresh();
};

// --- video → roto reference frames ------------------------------------------
$('btnVideo').onclick = () => $('fileVideo').click();
$('fileVideo').onchange = async e => {
  const file = e.target.files[0]; if (!file) return;
  try {
    status(`Decoding ${file.name}…`);
    const video = await loadVideoFile(file);
    const frames = await extractFrames(video, {
      fps: Math.min(project.fps, 12), width: project.width, height: project.height,
      onProgress: (d, t) => status(`Extracting frames… ${d}/${t}`),
    });
    const ref = addColumn(project, 'RotoRef');
    ref.opacity = 0.55;
    frames.forEach((fr, i) => {
      const d = createDrawing(`ref_${String(i + 1).padStart(3, '0')}`);
      d.image = fr.dataUrl;
      project.drawings[d.id] = d;
      ref.cells.push({ id: `cell_ref_${i}`, start: i, length: 1, label: d.label, drawingId: d.id });
    });
    project.frameCount = Math.max(project.frameCount, frames.length);
    status(`Extracted ${frames.length} reference frames into column “RotoRef” (55% opacity). Draw / roto over them.`);
  } catch (err) { status('Video failed: ' + err.message); }
  refresh();
};

worker.call('ping').then(({ engine }) => { $('fxEngine').textContent = engine; })
  .catch(() => { $('fxEngine').textContent = 'js'; });
refresh();
status('Draw on the canvas. Xsheet below at half canvas, Cel 1-bit + PaintMan fill ready, Space = play.');

// --- Cel 1-bit / PaintMan fill controls ---
for (const [id, fn] of [['celThr', v => { editor.celThreshold = +v; $('celThrVal').textContent = v; }],
                        ['celStab', v => editor.celStabilizer = v / 100],
                        ['celGap', v => { editor.celGap = +v; $('celGapVal').textContent = v; }]])
  $(id).oninput = e => fn(e.target.value);
$('celLeak').onchange = e => editor.celLeak = e.target.checked;
