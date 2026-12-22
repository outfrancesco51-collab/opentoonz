// Minimal JS glue for fx_kernel.wasm (no Emscripten runtime).
// Usage: const fx = await loadWasmFX(new URL('./fx_kernel.wasm', import.meta.url));
//        fx.apply(imageData.data, w, h, {grain, halation, vignette, chromatic, frame});
export async function loadWasmFX(source) {
  let bytes;
  if (source instanceof ArrayBuffer || ArrayBuffer.isView(source)) bytes = source;
  else {
    const res = await fetch(source);
    if (!res.ok) throw new Error(`fx_kernel.wasm fetch failed: ${res.status}`);
    bytes = await res.arrayBuffer();
  }
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const { memory, fx_version, fx_reset, fx_alloc, fx_apply } = instance.exports;
  if (!memory || !fx_apply) throw new Error('fx_kernel.wasm: missing exports');
  return {
    version: fx_version(),
    apply(data, w, h, { grain = 0, halation = 0, vignette = 0, chromatic = 0, frame = 0 } = {}) {
      fx_reset();
      const ptr = fx_alloc(data.length);
      if (!ptr) throw new Error('fx_kernel: frame too large for arena');
      // Re-read memory.buffer each call: it detaches if memory ever grows.
      new Uint8Array(memory.buffer, ptr, data.length).set(data);
      const rc = fx_apply(ptr, w, h, grain, halation, vignette, chromatic, frame | 0);
      if (rc !== 0) throw new Error(`fx_apply failed (${rc}): frame too large`);
      data.set(new Uint8Array(memory.buffer, ptr, data.length));
      return data;
    },
  };
}
