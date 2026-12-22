// Video frame extraction via <video> + canvas (rotoscoping reference), and
// mask rasterisation. Seeking is frame-stepped: seek, wait for 'seeked',
// capture. Browsers cannot seek with sub-frame precision on all codecs, so
// extracted frames are "nearest presented frame" — fine for roto reference.
export function loadVideoFile(file) {
  return new Promise((resolve, reject) => {
    const video = document.createElement('video');
    video.muted = true; video.playsInline = true; video.preload = 'auto';
    video.src = URL.createObjectURL(file);
    video.onloadedmetadata = () => resolve(video);
    video.onerror = () => reject(new Error('cannot decode this video in the browser'));
  });
}
const seekTo = (video, t) => new Promise(resolve => {
  const done = () => { video.removeEventListener('seeked', done); resolve(); };
  video.addEventListener('seeked', done);
  video.currentTime = Math.min(t, Math.max(0, video.duration - 0.001));
});
/**
 * Extract frames at `fps` between startSec..endSec (capped by maxFrames).
 * Returns [{time, dataUrl}] scaled to width×height. onProgress(done,total).
 */
export async function extractFrames(video, {
  fps = 12, width = 1280, height = 720, startSec = 0, endSec = null,
  maxFrames = 240, quality = 0.82, onProgress,
} = {}) {
  const end = endSec ?? video.duration;
  const total = Math.min(maxFrames, Math.max(1, Math.floor((end - startSec) * fps)));
  const canvas = document.createElement('canvas');
  canvas.width = width; canvas.height = height;
  const ctx = canvas.getContext('2d');
  const frames = [];
  for (let i = 0; i < total; i++) {
    const t = startSec + i / fps;
    await seekTo(video, t);
    // Letterbox-fit the video into the project frame.
    const scale = Math.min(width / video.videoWidth, height / video.videoHeight);
    const dw = video.videoWidth * scale, dh = video.videoHeight * scale;
    ctx.fillStyle = '#000'; ctx.fillRect(0, 0, width, height);
    ctx.drawImage(video, (width - dw) / 2, (height - dh) / 2, dw, dh);
    frames.push({ time: t, dataUrl: canvas.toDataURL('image/jpeg', quality) });
    onProgress?.(i + 1, total);
  }
  return frames;
}
/** Rasterise an interpolated roto polygon into an alpha mask canvas. */
export function maskToCanvas(points, width, height, feather = 0) {
  const canvas = document.createElement('canvas');
  canvas.width = width; canvas.height = height;
  const ctx = canvas.getContext('2d');
  if (!points?.length) return canvas;
  if (feather > 0) ctx.filter = `blur(${feather}px)`;
  ctx.fillStyle = '#fff';
  ctx.beginPath();
  points.forEach(([x, y], i) => i ? ctx.lineTo(x, y) : ctx.moveTo(x, y));
  ctx.closePath(); ctx.fill();
  return canvas;
}
