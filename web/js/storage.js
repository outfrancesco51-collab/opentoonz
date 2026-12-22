// Huge-project storage: projects are serialised, split into 1 MiB chunks and
// described by a manifest (sizes + FNV-1a checksums). Backends: OPFS
// (Origin Private File System, preferred) and IndexedDB. Chunking keeps any
// single record/file small, lets saves stream, and makes corruption localised
// to one chunk instead of the whole project.
export const CHUNK_SIZE = 1024 * 1024; // 1 MiB

export function fnv1a(bytes) {
  let h = 0x811c9dc5;
  for (let i = 0; i < bytes.length; i++) { h ^= bytes[i]; h = Math.imul(h, 0x01000193); }
  return (h >>> 0).toString(16).padStart(8, '0');
}
export function chunkBytes(bytes, chunkSize = CHUNK_SIZE) {
  const chunks = [];
  for (let off = 0; off < bytes.length; off += chunkSize)
    chunks.push(bytes.subarray(off, Math.min(bytes.length, off + chunkSize)));
  if (!chunks.length) chunks.push(new Uint8Array(0));
  return chunks;
}
export function buildManifest(name, bytes, chunkSize = CHUNK_SIZE) {
  const chunks = chunkBytes(bytes, chunkSize);
  return {
    format: 'opentoonz-web-chunked', version: 1, name,
    createdAt: new Date().toISOString(), chunkSize,
    totalSize: bytes.length, checksum: fnv1a(bytes),
    chunks: chunks.map((c, index) => ({ index, size: c.length, checksum: fnv1a(c) })),
  };
}
export function reassemble(manifest, chunkList) {
  if (chunkList.length !== manifest.chunks.length)
    throw new Error(`chunk count ${chunkList.length} != manifest ${manifest.chunks.length}`);
  const out = new Uint8Array(manifest.totalSize);
  let off = 0;
  manifest.chunks.forEach((meta, i) => {
    const c = chunkList[i];
    if (c.length !== meta.size) throw new Error(`chunk ${i}: size ${c.length} != ${meta.size}`);
    if (fnv1a(c) !== meta.checksum) throw new Error(`chunk ${i}: checksum mismatch (corrupt)`);
    out.set(c, off); off += c.length;
  });
  if (fnv1a(out) !== manifest.checksum) throw new Error('whole-project checksum mismatch');
  return out;
}
export const serializeProject = p => new TextEncoder().encode(JSON.stringify(p));
export const deserializeProject = bytes => JSON.parse(new TextDecoder().decode(bytes));

// --- OPFS backend -----------------------------------------------------------
export const opfsSupported = () =>
  typeof navigator !== 'undefined' && !!navigator.storage?.getDirectory;
async function opfsDir(name, create = false) {
  const root = await navigator.storage.getDirectory();
  const app = await root.getDirectoryHandle('opentoonz-web', { create: true });
  return app.getDirectoryHandle(name.replace(/[^\w.-]+/g, '_'), { create });
}
export async function saveOPFS(name, bytes, onProgress) {
  const manifest = buildManifest(name, bytes);
  const chunks = chunkBytes(bytes, manifest.chunkSize);
  const dir = await opfsDir(name, true);
  for (let i = 0; i < chunks.length; i++) {
    const fh = await dir.getFileHandle(`chunk-${String(i).padStart(6, '0')}.bin`, { create: true });
    const w = await fh.createWritable();
    await w.write(chunks[i]); await w.close();
    onProgress?.(i + 1, chunks.length);
  }
  const mh = await dir.getFileHandle('manifest.json', { create: true });
  const mw = await mh.createWritable();
  await mw.write(JSON.stringify(manifest)); await mw.close();
  return manifest;
}
export async function loadOPFS(name, onProgress) {
  const dir = await opfsDir(name);
  const manifest = JSON.parse(await (await (await dir.getFileHandle('manifest.json')).getFile()).text());
  const chunks = [];
  for (const meta of manifest.chunks) {
    const f = await (await dir.getFileHandle(`chunk-${String(meta.index).padStart(6, '0')}.bin`)).getFile();
    chunks.push(new Uint8Array(await f.arrayBuffer()));
    onProgress?.(chunks.length, manifest.chunks.length);
  }
  return { manifest, bytes: reassemble(manifest, chunks) };
}

// --- IndexedDB backend ------------------------------------------------------
function idb() {
  return new Promise((resolve, reject) => {
    const req = indexedDB.open('opentoonz-web', 1);
    req.onupgradeneeded = () => {
      req.result.createObjectStore('manifests', { keyPath: 'name' });
      req.result.createObjectStore('chunks'); // key: `${name}:${index}`
    };
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
}
const tx = (db, stores, mode, fn) => new Promise((resolve, reject) => {
  const t = db.transaction(stores, mode);
  const r = fn(t);
  t.oncomplete = () => resolve(r?.result);
  t.onerror = () => reject(t.error);
});
export async function saveIDB(name, bytes, onProgress) {
  const manifest = buildManifest(name, bytes);
  const chunks = chunkBytes(bytes, manifest.chunkSize);
  const db = await idb();
  for (let i = 0; i < chunks.length; i++) {
    // One transaction per chunk: a multi-hundred-MB project never needs a
    // single giant transaction, and progress is real.
    await tx(db, ['chunks'], 'readwrite',
      t => t.objectStore('chunks').put(chunks[i], `${name}:${i}`));
    onProgress?.(i + 1, chunks.length);
  }
  await tx(db, ['manifests'], 'readwrite', t => t.objectStore('manifests').put(manifest));
  db.close();
  return manifest;
}
export async function loadIDB(name, onProgress) {
  const db = await idb();
  const manifest = await tx(db, ['manifests'], 'readonly',
    t => t.objectStore('manifests').get(name));
  if (!manifest) { db.close(); throw new Error(`no IndexedDB project "${name}"`); }
  const chunks = [];
  for (const meta of manifest.chunks) {
    const c = await tx(db, ['chunks'], 'readonly',
      t => t.objectStore('chunks').get(`${name}:${meta.index}`));
    if (!c) { db.close(); throw new Error(`missing chunk ${meta.index}`); }
    chunks.push(c instanceof Uint8Array ? c : new Uint8Array(c));
    onProgress?.(chunks.length, manifest.chunks.length);
  }
  db.close();
  return { manifest, bytes: reassemble(manifest, chunks) };
}
/** Save to OPFS when available, else IndexedDB. Returns {backend, manifest}. */
export async function saveProject(name, project, onProgress) {
  const bytes = serializeProject(project);
  if (opfsSupported()) return { backend: 'OPFS', manifest: await saveOPFS(name, bytes, onProgress) };
  return { backend: 'IndexedDB', manifest: await saveIDB(name, bytes, onProgress) };
}
export async function loadProject(name, onProgress) {
  const { manifest, bytes } = opfsSupported()
    ? await loadOPFS(name, onProgress).catch(() => loadIDB(name, onProgress))
    : await loadIDB(name, onProgress);
  return { manifest, project: deserializeProject(bytes) };
}
