// Node logic tests: model, Godot v1 schema round-trip, chunked storage
// manifest, JS FX vs WASM kernel parity. Run: node tests/test_logic.mjs
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import {
  createProject, addDrawingCell, cellAt, retimeColumn, setCellLength,
  onionPlan, validateProject, createMask, setMaskKeyframe, maskAtFrame,
} from '../js/model.js';
import { toGodotV1, fromGodotV1 } from '../js/schema.js';
import { buildManifest, chunkBytes, reassemble, CHUNK_SIZE, fnv1a } from '../js/storage.js';
import { applyFX } from '../js/fx.js';
import { loadWasmFX } from '../wasm/fx_glue.js';

let n = 0; const ok = (name, fn) => { fn(); console.log(`ok ${++n} - ${name}`); };
const okAsync = async (name, fn) => { await fn(); console.log(`ok ${++n} - ${name}`); };

// --- model / retiming -------------------------------------------------------
const p = createProject({ fps: 24, frameCount: 48 });
const colA = p.columns[1];
addDrawingCell(p, colA, 12, 12); addDrawingCell(p, colA, 24, 24);
ok('cells placed, cellAt honours holds', () => {
  assert.equal(cellAt(colA, 0).label, 'a_001');
  assert.equal(cellAt(colA, 11).label, 'a_001');
  assert.equal(cellAt(colA, 12).label, 'a_002');
  assert.equal(cellAt(colA, 47).label, 'a_003');
  assert.deepEqual(validateProject(p), []);
});
ok('retime on 2s then 1s then 3s', () => {
  retimeColumn(p, colA, 2);
  assert.deepEqual(colA.cells.map(c => [c.start, c.length]), [[0, 2], [2, 2], [4, 2]]);
  retimeColumn(p, colA, 1);
  assert.deepEqual(colA.cells.map(c => c.start), [0, 1, 2]);
  retimeColumn(p, colA, 3);
  assert.deepEqual(colA.cells.map(c => [c.start, c.length]), [[0, 3], [3, 3], [6, 3]]);
});
ok('setCellLength clamps against next cell', () => {
  assert.equal(setCellLength(colA, colA.cells[0], 99), 3);
});
ok('onion plan: prev red, next green, falloff', () => {
  const plan = onionPlan(p, colA, 3, 1, 1);
  assert.equal(plan.length, 2);
  assert.equal(plan[0].tint, '#e5484d'); assert.equal(plan[1].tint, '#46a758');
});

// --- Godot schema v1 ---------------------------------------------------------
ok('export matches Godot v1 contract', () => {
  const j = toGodotV1(p);
  assert.equal(j.schemaVersion, 1); assert.equal(j.fps, 24);
  assert.ok(j.frameCount >= 9);
  for (const c of j.columns) for (const cell of c.cells) {
    assert.ok(Number.isInteger(cell.start) && Number.isInteger(cell.length));
    assert.equal(typeof cell.label, 'string');
  }
});
ok('round-trip with embedded drawings is lossless', () => {
  p.drawings[colA.cells[0].drawingId].strokes.push(
    { color: '#000', size: 3, erase: false, points: [[1, 2, 1], [3, 4, 1]] });
  const back = fromGodotV1(JSON.parse(JSON.stringify(toGodotV1(p))));
  assert.equal(back.columns.length, p.columns.length);
  const d = back.drawings[back.columns[1].cells[0].drawingId];
  assert.equal(d.strokes.length, 1);
});
ok('plain Godot sample imports (no extension)', () => {
  const sample = { schemaVersion: 1, fps: 24, frameCount: 48, columns: [
    { name: 'BG', type: 'level', cells: [{ start: 0, length: 48, label: 'bg_001' }] },
    { name: 'A', type: 'level', cells: [
      { start: 0, length: 12, label: 'a_001', texture: 'res://art/a_001.png' },
      { start: 12, length: 12, label: 'a_002' }] },
    { name: 'Camera', type: 'camera', cells: [{ start: 0, length: 48, label: 'cam_static' }] },
  ] };
  const imp = fromGodotV1(sample);
  assert.equal(imp.frameCount, 48);
  const a = imp.columns[1];
  assert.equal(imp.drawings[a.cells[0].drawingId].image, 'res://art/a_001.png');
  assert.notEqual(a.cells[0].drawingId, a.cells[1].drawingId);
});
ok('bad schema rejected', () => {
  assert.throws(() => fromGodotV1({ schemaVersion: 2 }), /schemaVersion/);
  assert.throws(() => fromGodotV1({ schemaVersion: 1, fps: 0, frameCount: 1, columns: [] }), /invalid/);
});

// --- chunked storage ---------------------------------------------------------
ok('2.5 MiB payload -> 3 chunks, manifest, verified reassembly', () => {
  const bytes = new Uint8Array(2.5 * 1024 * 1024);
  for (let i = 0; i < bytes.length; i++) bytes[i] = i % 251;
  const manifest = buildManifest('big', bytes);
  assert.equal(manifest.chunkSize, CHUNK_SIZE);
  assert.equal(manifest.chunks.length, 3);
  assert.equal(manifest.chunks[2].size, 0.5 * 1024 * 1024);
  const back = reassemble(manifest, chunkBytes(bytes));
  assert.equal(fnv1a(back), manifest.checksum);
  assert.deepEqual(back.subarray(0, 100), bytes.subarray(0, 100));
});
ok('corrupt chunk is detected', () => {
  const bytes = new TextEncoder().encode('hello opentoonz');
  const manifest = buildManifest('x', bytes, 4);
  const chunks = chunkBytes(bytes, 4).map(c => c.slice());
  chunks[1][0] ^= 0xff;
  assert.throws(() => reassemble(manifest, chunks), /checksum/);
});

// --- roto interpolation ------------------------------------------------------
ok('mask keyframes interpolate and hold ends', () => {
  const m = createMask();
  setMaskKeyframe(m, 0, [[0, 0], [10, 0], [10, 10]]);
  setMaskKeyframe(m, 10, [[10, 0], [20, 0], [20, 10]]);
  assert.deepEqual(maskAtFrame(m, 5)[0], [5, 0]);
  assert.deepEqual(maskAtFrame(m, -3)[0], [0, 0]);
  assert.deepEqual(maskAtFrame(m, 99)[0], [10, 0]);
});

// --- FX: JS vs WASM ----------------------------------------------------------
const W = 64, H = 48;
const makeFrame = () => {
  const d = new Uint8ClampedArray(W * H * 4);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const i = (y * W + x) * 4;
    d[i] = x * 4; d[i + 1] = y * 5; d[i + 2] = 128; d[i + 3] = 255;
  }
  // bright spot for halation
  const c = ((H / 2) * W + W / 2) * 4; d[c] = d[c + 1] = d[c + 2] = 255;
  return d;
};
const opts = { grain: 0.2, halation: 0.8, vignette: 0.9, chromatic: 2, frame: 7 };
ok('JS FX: vignette darkens corners, grain is deterministic', () => {
  const a = applyFX(makeFrame(), W, H, opts);
  const b = applyFX(makeFrame(), W, H, opts);
  assert.deepEqual(a, b);
  const corner = a[0], centreG = a[((H / 2) * W + W / 2) * 4 + 1];
  assert.ok(corner < 40, `corner ${corner} should be darkened`);
  assert.ok(centreG > 200, `centre green ${centreG} (bright spot + halation)`);
});
await okAsync('WASM kernel loads, matches JS within rounding', async () => {
  const bytes = await readFile(new URL('../wasm/fx_kernel.wasm', import.meta.url));
  const fx = await loadWasmFX(bytes);
  assert.equal(fx.version, 1);
  const js = applyFX(makeFrame(), W, H, opts);
  const wa = fx.apply(makeFrame(), W, H, opts);
  let maxDiff = 0;
  for (let i = 0; i < js.length; i++) maxDiff = Math.max(maxDiff, Math.abs(js[i] - wa[i]));
  console.log(`   JS vs WASM max channel diff: ${maxDiff}`);
  assert.ok(maxDiff <= 2, `maxDiff ${maxDiff}`);
});

console.log(`\n${n} tests passed`);
