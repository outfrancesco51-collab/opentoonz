// Web Worker: FX (WASM kernel with JS fallback) + export serialisation off
// the main thread, so playback/drawing never block on a 4K frame or a
// multi-hundred-MB project JSON.
import { applyFX } from './fx.js';
import { loadWasmFX } from '../wasm/fx_glue.js';
import { toGodotV1 } from './schema.js';
import { buildManifest, chunkBytes, serializeProject } from './storage.js';

let wasmFX = null, wasmTried = false;
async function getFX() {
  if (!wasmTried) {
    wasmTried = true;
    try { wasmFX = await loadWasmFX(new URL('../wasm/fx_kernel.wasm', import.meta.url)); }
    catch { wasmFX = null; } // JS fallback below; reported in every reply
  }
  return wasmFX;
}

self.onmessage = async e => {
  const { id, type, payload } = e.data;
  try {
    if (type === 'fx') {
      const { buffer, width, height, opts } = payload;
      const data = new Uint8ClampedArray(buffer);
      const fx = await getFX();
      let engine = 'js';
      if (fx) { try { fx.apply(data, width, height, opts); engine = `wasm v${fx.version}`; }
                catch { applyFX(data, width, height, opts); } }
      else applyFX(data, width, height, opts);
      self.postMessage({ id, ok: true, engine, buffer: data.buffer }, [data.buffer]);
    } else if (type === 'export-godot') {
      const json = JSON.stringify(toGodotV1(payload.project, payload.opts), null, 2);
      self.postMessage({ id, ok: true, json });
    } else if (type === 'chunk-project') {
      // Serialise + chunk + manifest here; chunks are transferred back so the
      // main thread only writes them to OPFS/IndexedDB.
      const bytes = serializeProject(payload.project);
      const manifest = buildManifest(payload.name, bytes);
      const chunks = chunkBytes(bytes).map(c => c.slice().buffer);
      self.postMessage({ id, ok: true, manifest, chunks }, chunks);
    } else if (type === 'ping') {
      const fx = await getFX();
      self.postMessage({ id, ok: true, engine: fx ? `wasm v${fx.version}` : 'js' });
    } else {
      self.postMessage({ id, ok: false, error: `unknown message ${type}` });
    }
  } catch (err) {
    self.postMessage({ id, ok: false, error: String(err?.message || err) });
  }
};
