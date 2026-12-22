// Xsheet / timeline grid: columns across, frames down (exposure-sheet style),
// with a horizontal strip view toggle handled by CSS class on the container.
// Only a window of frames around the playhead is rendered, so 10k-frame
// scenes stay responsive.
import { cellAt } from './model.js';

export class Timeline {
  constructor(el, { onSelect, onCellMenu }) {
    this.el = el; this.onSelect = onSelect; this.onCellMenu = onCellMenu;
    this.windowSize = 96;
  }
  render(project, frame, activeColIdx) {
    const start = Math.max(0, Math.min(frame - 12, project.frameCount - this.windowSize));
    const end = Math.min(project.frameCount, start + this.windowSize);
    const cols = project.columns;
    let html = '<table class="xsheet"><thead><tr><th class="fr">Fr</th>';
    cols.forEach((c, i) => {
      html += `<th class="${i === activeColIdx ? 'active' : ''}" data-col="${i}">${escapeHtml(c.name)}<span class="ctype">${c.type}</span></th>`;
    });
    html += '</tr></thead><tbody>';
    for (let f = start; f < end; f++) {
      const sec = f % project.fps === 0;
      html += `<tr class="${f === frame ? 'playhead' : ''} ${sec ? 'second' : ''}"><td class="fr" data-frame="${f}">${f + 1}</td>`;
      cols.forEach((col, ci) => {
        const cell = cellAt(col, f);
        if (!cell) { html += `<td class="empty" data-frame="${f}" data-col="${ci}"></td>`; return; }
        const isStart = cell.start === f;
        html += `<td class="cell ${isStart ? 'cell-start' : 'cell-hold'} ${ci === activeColIdx ? 'active-col' : ''}"
          data-frame="${f}" data-col="${ci}" data-cell="${cell.id}"
          title="${escapeHtml(cell.label)} · hold ${cell.length}">${isStart ? escapeHtml(cell.label) : '│'}</td>`;
      });
      html += '</tr>';
    }
    html += '</tbody></table>';
    if (project.frameCount > this.windowSize)
      html += `<div class="tl-window">frames ${start + 1}–${end} of ${project.frameCount} (window follows playhead)</div>`;
    this.el.innerHTML = html;
    this.el.querySelectorAll('td[data-frame], th[data-col]').forEach(td => {
      td.addEventListener('click', () => {
        const col = td.dataset.col !== undefined ? +td.dataset.col : activeColIdx;
        const fr = td.dataset.frame !== undefined ? +td.dataset.frame : frame;
        this.onSelect(fr, col, td.dataset.cell || null);
      });
      td.addEventListener('contextmenu', e => {
        e.preventDefault();
        if (td.dataset.cell) this.onCellMenu(+td.dataset.col, td.dataset.cell);
      });
    });
  }
}
export const escapeHtml = s => String(s).replace(/[&<>"']/g,
  c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
