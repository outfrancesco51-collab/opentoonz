// Promise wrapper over worker.js with transferable buffers.
export class WorkerClient {
  constructor() {
    this.worker = new Worker(new URL('./worker.js', import.meta.url), { type: 'module' });
    this.seq = 0; this.pending = new Map();
    this.worker.onmessage = e => {
      const { id, ok, error, ...rest } = e.data;
      const p = this.pending.get(id);
      if (!p) return;
      this.pending.delete(id);
      ok ? p.resolve(rest) : p.reject(new Error(error));
    };
    this.worker.onerror = e => {
      for (const p of this.pending.values()) p.reject(new Error(e.message || 'worker error'));
      this.pending.clear();
    };
  }
  call(type, payload = {}, transfer = []) {
    const id = ++this.seq;
    return new Promise((resolve, reject) => {
      this.pending.set(id, { resolve, reject });
      this.worker.postMessage({ id, type, payload }, transfer);
    });
  }
  async fx(imageData, opts) {
    const copy = new Uint8ClampedArray(imageData.data);
    const { buffer, engine } = await this.call('fx',
      { buffer: copy.buffer, width: imageData.width, height: imageData.height, opts },
      [copy.buffer]);
    return { data: new Uint8ClampedArray(buffer), engine };
  }
}
