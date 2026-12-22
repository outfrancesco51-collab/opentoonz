#include "moderntimeline.h"

#include <QEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QSizePolicy>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QtMath>
#include "../theme/thememanager.h"

namespace OTModern {

namespace {

// Smallest "nice" frame step (1, 2, 5, 10, 20, 50, ...) whose on-screen
// spacing is at least minSpacingPx at the given zoom.
int niceStep(double zoom, double minSpacingPx) {
  int step = 1;
  while (step * zoom < minSpacingPx) {
    // 1 -> 2 -> 5 -> 10 -> 20 -> 50 -> ...
    const int digit = step;
    int power       = 1;
    while (digit / (power * 10) > 0) power *= 10;
    const int lead = digit / power;
    step = (lead == 1) ? 2 * power : (lead == 2) ? 5 * power : 10 * power;
  }
  return step;
}

int frameAtContentX(int x, double zoom, int scrollOffset) {
  return qFloor((x - ModernTimeline::kHeaderWidth + scrollOffset) / zoom);
}

}  // namespace

// ---------------------------------------------------------------
// ModernTimeline
// ---------------------------------------------------------------

ModernTimeline::ModernTimeline(QWidget *parent) : QWidget(parent) {
  // Distinct from the dock panel's object name ("ModernTimeline").
  setObjectName("ModernTimelineWidget");
  // Never below ruler + 3 tracks + horizontal scrollbar: below this the
  // bottom of the timeline (last tracks, scrollbar) was cut off.
  setMinimumHeight(kMinimumHeight);
  setMinimumWidth(kHeaderWidth + 160);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

  m_mainLayout = new QVBoxLayout(this);
  m_mainLayout->setContentsMargins(0, 0, 0, 0);
  m_mainLayout->setSpacing(0);

  m_ruler = new TimelineRuler(this);
  m_ruler->setFixedHeight(kRulerHeight);
  m_ruler->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_mainLayout->addWidget(m_ruler);

  // Tracks scroll vertically when they do not fit the dock height
  // instead of overflowing/clipping below it.
  m_tracksContainer = new QWidget(this);
  m_tracksContainer->setObjectName("ModernTimelineTracks");
  m_tracksLayout = new QVBoxLayout(m_tracksContainer);
  m_tracksLayout->setContentsMargins(0, 0, 0, 0);
  m_tracksLayout->setSpacing(0);
  m_tracksLayout->addStretch(1);

  m_tracksScroll = new QScrollArea(this);
  m_tracksScroll->setObjectName("ModernTimelineScrollArea");
  m_tracksScroll->setWidget(m_tracksContainer);
  m_tracksScroll->setWidgetResizable(true);
  m_tracksScroll->setFrameShape(QFrame::NoFrame);
  m_tracksScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  m_tracksScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  m_tracksScroll->setMinimumHeight(kMinVisibleTracks * kTrackHeight);
  m_tracksScroll->setSizePolicy(QSizePolicy::Expanding,
                                QSizePolicy::Expanding);
  m_tracksScroll->viewport()->installEventFilter(this);
  m_mainLayout->addWidget(m_tracksScroll, 1);

  m_scrollBar = new QScrollBar(Qt::Horizontal, this);
  m_scrollBar->setObjectName("ModernTimelineScrollBar");
  m_scrollBar->setAccessibleName(tr("Timeline horizontal scroll"));
  m_scrollBar->setFixedHeight(kScrollBarHeight);
  m_scrollBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_mainLayout->addWidget(m_scrollBar);
  connect(m_scrollBar, &QScrollBar::valueChanged, this,
          [this](int value) { setScrollOffset(value); });

  connect(m_ruler, &TimelineRuler::pressed, this, [this](int frame) {
    m_scrubbing  = true;
    m_scrubTrack = -1;
    selectAndSeek(m_selectedTrack, frame);
  });
  connect(m_ruler, &TimelineRuler::scrubbed, this, [this](int frame) {
    if (m_scrubbing && m_scrubTrack == -1)
      selectAndSeek(m_selectedTrack, frame);
  });
  connect(m_ruler, &TimelineRuler::released, this,
          [this]() { m_scrubbing = false; });

  connect(&OTTheme::ThemeManager::instance(),
          &OTTheme::ThemeManager::themeChanged, this, [this](OTTheme::ThemeId) {
            update();
            m_ruler->update();
            for (auto *t : m_tracks) t->update();
          });

  updateScrollBar();
}

ModernTimeline::~ModernTimeline() = default;

QSize ModernTimeline::sizeHint() const {
  return QSize(720, kPreferredHeight);
}

QSize ModernTimeline::minimumSizeHint() const {
  return QSize(kHeaderWidth + 160, kMinimumHeight);
}

void ModernTimeline::updateTracksMinimumHeight() {
  int total = 0;
  for (const auto *t : m_tracks) total += t->height();
  // widgetResizable grows the container to the viewport; this minimum is
  // what makes the vertical scrollbar appear instead of clipping rows.
  m_tracksContainer->setMinimumHeight(total);
}

void ModernTimeline::setFrameCount(int count) {
  if (count < 1) count = 1;
  if (m_frameCount == count) return;
  m_frameCount = count;
  m_ruler->setFrameCount(count);
  for (auto *t : m_tracks) t->setFrameCount(count);
  if (m_currentFrame > count - 1) setCurrentFrame(count - 1);
  m_selectedFrame = qBound(0, m_selectedFrame, count - 1);
  applySelectionToTracks();
  updateScrollBar();
  emit frameCountChanged(count);
  update();
}

void ModernTimeline::setCurrentFrame(int frame) {
  frame = qBound(0, frame, m_frameCount - 1);
  if (m_currentFrame == frame) return;
  m_currentFrame = frame;
  m_ruler->setCurrentFrame(frame);
  for (auto *t : m_tracks) t->setCurrentFrame(frame);
  emit currentFrameChanged(frame);
}

int ModernTimeline::addTrack(TrackType type, const QString &name) {
  auto *track = new TimelineTrack(type, name, m_tracksContainer);
  track->setFrameCount(m_frameCount);
  track->setZoom(m_zoom);
  track->setCurrentFrame(m_currentFrame);
  track->setScrollOffset(m_scrollOffset);
  const int index = m_tracks.size();
  track->setAlternateRow(index % 2 == 1);
  track->setSelection(index == m_selectedTrack, m_selectedFrame);
  m_tracks.append(track);
  // Insert before the trailing stretch.
  m_tracksLayout->insertWidget(m_tracksLayout->count() - 1, track);

  connect(track, &TimelineTrack::pressed, this,
          [this, track](int frame, bool inHeader) {
            const int idx = m_tracks.indexOf(track);
            if (idx < 0) return;
            if (inHeader) {
              m_scrubbing = false;
              selectTrackOnly(idx);
            } else {
              m_scrubbing  = true;
              m_scrubTrack = idx;
              selectAndSeek(idx, frame);
            }
          });
  connect(track, &TimelineTrack::scrubbed, this, [this, track](int frame) {
    const int idx = m_tracks.indexOf(track);
    if (m_scrubbing && idx >= 0 && idx == m_scrubTrack)
      selectAndSeek(idx, frame);
  });
  connect(track, &TimelineTrack::released, this,
          [this]() { m_scrubbing = false; });

  updateTracksMinimumHeight();
  emit trackAdded(index);
  return index;
}

void ModernTimeline::clearTracks() {
  for (auto *t : m_tracks) {
    m_tracksLayout->removeWidget(t);
    t->hide();  // deleteLater() alone would leave it painting over new tracks
    t->deleteLater();
  }
  m_tracks.clear();
  updateTracksMinimumHeight();
  m_scrubbing = false;
  if (m_selectedTrack != -1) {
    m_selectedTrack = -1;
    emit selectionChanged();
  }
}

void ModernTimeline::setTrackCells(int index,
                                   const QVector<TimelineCell> &cells) {
  if (index < 0 || index >= m_tracks.size()) return;
  m_tracks.at(index)->setCells(cells);
}

QVector<TimelineCell> ModernTimeline::trackCells(int index) const {
  if (index < 0 || index >= m_tracks.size()) return {};
  return m_tracks.at(index)->cells();
}

void ModernTimeline::setTrackWaveform(int index, const WaveformPeaks &peaks) {
  if (index < 0 || index >= m_tracks.size()) return;
  m_tracks.at(index)->setWaveform(peaks);
}

bool ModernTimeline::trackHasWaveform(int index) const {
  if (index < 0 || index >= m_tracks.size()) return false;
  return m_tracks.at(index)->hasWaveform();
}

void ModernTimeline::setZoom(double pxPerFrame) {
  pxPerFrame = qBound(0.25, pxPerFrame, 64.0);
  if (qFuzzyCompare(m_zoom, pxPerFrame)) return;
  m_zoom = pxPerFrame;
  m_ruler->setZoom(m_zoom);
  for (auto *t : m_tracks) t->setZoom(m_zoom);
  updateScrollBar();
  emit zoomChanged(m_zoom);
  update();
}

int ModernTimeline::maxScrollOffset() const {
  const int contentPx  = qCeil(m_frameCount * m_zoom);
  const int viewportPx = qMax(0, width() - kHeaderWidth);
  return qMax(0, contentPx - viewportPx);
}

void ModernTimeline::setScrollOffset(int offsetPx) {
  offsetPx = qBound(0, offsetPx, maxScrollOffset());
  if (m_scrollOffset == offsetPx) {
    // Still keep the scrollbar in sync (e.g. after a range change).
    if (m_scrollBar->value() != offsetPx) {
      const QSignalBlocker blocker(m_scrollBar);
      m_scrollBar->setValue(offsetPx);
    }
    return;
  }
  m_scrollOffset = offsetPx;
  m_ruler->setScrollOffset(offsetPx);
  for (auto *t : m_tracks) t->setScrollOffset(offsetPx);
  if (m_scrollBar->value() != offsetPx) {
    const QSignalBlocker blocker(m_scrollBar);
    m_scrollBar->setValue(offsetPx);
  }
  emit scrollOffsetChanged(offsetPx);
}

void ModernTimeline::updateScrollBar() {
  const int maxOffset  = maxScrollOffset();
  const int viewportPx = qMax(0, width() - kHeaderWidth);
  m_scrollBar->setRange(0, maxOffset);
  m_scrollBar->setPageStep(qMax(1, viewportPx));
  m_scrollBar->setSingleStep(qMax(1, qRound(m_zoom)));
  m_scrollBar->setEnabled(maxOffset > 0);
  setScrollOffset(m_scrollOffset);  // clamps if the content shrank
}

void ModernTimeline::setSelection(int track, int frame) {
  track = (track >= 0 && track < m_tracks.size()) ? track : -1;
  frame = qBound(0, frame, m_frameCount - 1);
  if (m_selectedTrack == track && m_selectedFrame == frame) return;
  m_selectedTrack = track;
  m_selectedFrame = frame;
  applySelectionToTracks();
  emit selectionChanged();
}

void ModernTimeline::applySelectionToTracks() {
  for (int i = 0; i < m_tracks.size(); ++i)
    m_tracks.at(i)->setSelection(i == m_selectedTrack, m_selectedFrame);
}

void ModernTimeline::selectAndSeek(int track, int frame) {
  frame = qBound(0, frame, m_frameCount - 1);
  const bool selectionChangedNow =
      (track != m_selectedTrack || frame != m_selectedFrame);
  m_selectedTrack = track;
  m_selectedFrame = frame;
  applySelectionToTracks();
  if (selectionChangedNow) emit selectionChanged();
  if (track >= 0) emit cellSelected(track, frame);
  setCurrentFrame(frame);
}

void ModernTimeline::selectTrackOnly(int track) {
  const bool selectionChangedNow =
      (track != m_selectedTrack || m_currentFrame != m_selectedFrame);
  m_selectedTrack = track;
  m_selectedFrame = m_currentFrame;
  applySelectionToTracks();
  if (selectionChangedNow) emit selectionChanged();
  emit cellSelected(track, m_selectedFrame);
}

int ModernTimeline::frameAtX(int x) const {
  return frameAtContentX(x, m_zoom, m_scrollOffset);
}

void ModernTimeline::resizeEvent(QResizeEvent *e) {
  QWidget::resizeEvent(e);
  updateScrollBar();
}

bool ModernTimeline::eventFilter(QObject *watched, QEvent *event) {
  if (watched == m_tracksScroll->viewport() &&
      event->type() == QEvent::Wheel) {
    // Zoom / horizontal scroll win; plain vertical wheel falls through
    // to the scroll area so the track list scrolls.
    if (handleWheel(static_cast<QWheelEvent *>(event))) return true;
  }
  return QWidget::eventFilter(watched, event);
}

void ModernTimeline::wheelEvent(QWheelEvent *e) {
  if (!handleWheel(e)) QWidget::wheelEvent(e);
}

bool ModernTimeline::handleWheel(QWheelEvent *e) {
  const int deltaX = e->angleDelta().x();
  const int deltaY = e->angleDelta().y();

  if (e->modifiers() & Qt::ControlModifier) {
    if (deltaY == 0) return false;
    // Anchor the zoom at the frame under the cursor (content area only).
    const int cursorX    = e->pos().x();
    const bool inContent = cursorX >= kHeaderWidth;
    const double anchorFrame =
        inContent ? (cursorX - kHeaderWidth + m_scrollOffset) / m_zoom : 0.0;
    setZoom(m_zoom * (deltaY > 0 ? 1.25 : 0.8));
    if (inContent)
      setScrollOffset(qRound(anchorFrame * m_zoom - (cursorX - kHeaderWidth)));
    e->accept();
    return true;
  }

  // Horizontal wheel, or Shift+wheel: scroll sideways.
  const bool shift = e->modifiers() & Qt::ShiftModifier;
  if (deltaX != 0 || shift) {
    const int delta = (deltaX != 0) ? deltaX : deltaY;
    if (delta != 0) {
      // One notch (120) scrolls ~48 px; pixelDelta wins when available.
      const int px =
          !e->pixelDelta().isNull()
              ? (deltaX != 0 ? e->pixelDelta().x() : e->pixelDelta().y())
              : qRound(delta * 48.0 / 120.0);
      setScrollOffset(m_scrollOffset - px);
      e->accept();
      return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------
// TimelineRuler
// ---------------------------------------------------------------

TimelineRuler::TimelineRuler(QWidget *parent) : QWidget(parent) {
  setObjectName("ModernTimelineHeader");
  setCursor(Qt::CrossCursor);
}

void TimelineRuler::setFrameCount(int count) {
  m_frameCount = count;
  update();
}

void TimelineRuler::setZoom(double zoom) {
  m_zoom = zoom;
  update();
}

void TimelineRuler::setCurrentFrame(int frame) {
  m_currentFrame = frame;
  update();
}

void TimelineRuler::setScrollOffset(int offsetPx) {
  m_scrollOffset = offsetPx;
  update();
}

int TimelineRuler::frameAtX(int x) const {
  return frameAtContentX(x, m_zoom, m_scrollOffset);
}

void TimelineRuler::mousePressEvent(QMouseEvent *e) {
  if (e->button() == Qt::LeftButton &&
      e->pos().x() >= ModernTimeline::kHeaderWidth) {
    emit pressed(frameAtX(e->pos().x()));
    e->accept();
    return;
  }
  QWidget::mousePressEvent(e);
}

void TimelineRuler::mouseMoveEvent(QMouseEvent *e) {
  if (e->buttons() & Qt::LeftButton) {
    emit scrubbed(frameAtX(e->pos().x()));
    e->accept();
    return;
  }
  QWidget::mouseMoveEvent(e);
}

void TimelineRuler::mouseReleaseEvent(QMouseEvent *e) {
  if (e->button() == Qt::LeftButton) emit released();
  QWidget::mouseReleaseEvent(e);
}

void TimelineRuler::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, false);
  const auto &c     = OTTheme::ThemeManager::instance().colors();
  const int headerW = ModernTimeline::kHeaderWidth;

  p.fillRect(rect(), c.timelineHeaderBg);

  // Ticks + labels, clipped to the content area so they slide under the header.
  p.save();
  p.setClipRect(headerW, 0, width() - headerW, height());
  const int firstFrame = qMax(0, qFloor(m_scrollOffset / m_zoom));
  const int lastFrame  = qMin(
       m_frameCount - 1, qCeil((m_scrollOffset + width() - headerW) / m_zoom));
  const int minorStep = niceStep(m_zoom, 6.0);
  const int majorStep = niceStep(m_zoom, 56.0);
  for (int f = (firstFrame / minorStep) * minorStep; f <= lastFrame;
       f += minorStep) {
    if (f < 0) continue;
    const int x = headerW + qRound(f * m_zoom) - m_scrollOffset;
    if (f % majorStep == 0) {
      p.setPen(c.timelineGridMajor);
      p.drawLine(x, height() - 12, x, height() - 1);
      p.setPen(c.textPrimary);
      p.drawText(x + 3, height() - 15, QString::number(f));
    } else {
      p.setPen(c.timelineGrid);
      p.drawLine(x, height() - 7, x, height() - 1);
    }
  }

  // Playhead: accent line + grab handle, readable on both themes.
  const int px = headerW + qRound(m_currentFrame * m_zoom) - m_scrollOffset;
  p.setPen(QPen(c.playhead, 2));
  p.drawLine(px, 0, px, height());
  p.setPen(Qt::NoPen);
  p.setBrush(c.playhead);
  const QPoint handle[3] = {QPoint(px - 6, 0), QPoint(px + 6, 0),
                            QPoint(px, 9)};
  p.drawPolygon(handle, 3);
  p.restore();

  p.setPen(c.border);
  p.drawLine(headerW - 1, 0, headerW - 1, height());
  p.drawLine(0, height() - 1, width(), height() - 1);
}

// ---------------------------------------------------------------
// TimelineTrack
// ---------------------------------------------------------------

TimelineTrack::TimelineTrack(TrackType type, const QString &name,
                             QWidget *parent)
    : QWidget(parent), m_type(type), m_name(name) {
  setObjectName("ModernTimelineTrack");
  setFixedHeight(type == TrackType::Audio ? ModernTimeline::kAudioTrackHeight
                                          : ModernTimeline::kTrackHeight);
  setCursor(Qt::CrossCursor);
}

void TimelineTrack::setFrameCount(int count) {
  m_frameCount = count;
  update();
}

void TimelineTrack::setZoom(double zoom) {
  m_zoom = zoom;
  update();
}

void TimelineTrack::setCurrentFrame(int frame) {
  m_currentFrame = frame;
  update();
}

void TimelineTrack::setScrollOffset(int offsetPx) {
  m_scrollOffset = offsetPx;
  update();
}

void TimelineTrack::setAlternateRow(bool alternate) {
  if (m_alternate == alternate) return;
  m_alternate = alternate;
  update();
}

void TimelineTrack::setSelection(bool trackSelected, int selectedFrame) {
  m_selected      = trackSelected;
  m_selectedFrame = selectedFrame;
  update();
}

void TimelineTrack::setCells(const QVector<TimelineCell> &cells) {
  m_cells = cells;
  update();
}

void TimelineTrack::setWaveform(const WaveformPeaks &peaks) {
  m_peaks       = peaks;
  m_hasWaveform = !peaks.isEmpty();
  update();
}

int TimelineTrack::frameAtX(int x) const {
  return frameAtContentX(x, m_zoom, m_scrollOffset);
}

int TimelineTrack::frameToX(int frame) const {
  return ModernTimeline::kHeaderWidth + qRound(frame * m_zoom) - m_scrollOffset;
}

void TimelineTrack::mousePressEvent(QMouseEvent *e) {
  if (e->button() == Qt::LeftButton) {
    const bool inHeader = e->pos().x() < ModernTimeline::kHeaderWidth;
    emit pressed(frameAtX(e->pos().x()), inHeader);
    e->accept();
    return;
  }
  QWidget::mousePressEvent(e);
}

void TimelineTrack::mouseMoveEvent(QMouseEvent *e) {
  if (e->buttons() & Qt::LeftButton) {
    emit scrubbed(frameAtX(e->pos().x()));
    e->accept();
    return;
  }
  QWidget::mouseMoveEvent(e);
}

void TimelineTrack::mouseReleaseEvent(QMouseEvent *e) {
  if (e->button() == Qt::LeftButton) emit released();
  QWidget::mouseReleaseEvent(e);
}

void TimelineTrack::paintGrid(QPainter &p) const {
  const auto &c = OTTheme::ThemeManager::instance().colors();
  p.setPen(c.timelineGrid);
  const int headerW    = ModernTimeline::kHeaderWidth;
  const int firstFrame = qMax(0, qFloor(m_scrollOffset / m_zoom));
  const int lastFrame =
      qMin(m_frameCount, qCeil((m_scrollOffset + width() - headerW) / m_zoom));
  const int step = niceStep(m_zoom, 7.0);
  for (int f = (firstFrame / step) * step; f <= lastFrame; f += step) {
    if (f < 0) continue;
    const int x = frameToX(f);
    p.drawLine(x, 0, x, height());
  }
}

void TimelineTrack::paintCells(QPainter &p) const {
  const auto &c = OTTheme::ThemeManager::instance().colors();
  const QFontMetrics fm(font());
  for (const TimelineCell &cell : m_cells) {
    if (cell.length <= 0) continue;
    const int x1 = frameToX(cell.startFrame);
    const int x2 = frameToX(cell.startFrame + cell.length);
    if (x2 <= ModernTimeline::kHeaderWidth || x1 >= width()) continue;

    const bool isSelectedCell = m_selected &&
                                m_selectedFrame >= cell.startFrame &&
                                m_selectedFrame < cell.startFrame + cell.length;
    QRect rect(x1 + 1, 3, qMax(1, x2 - x1 - 2), height() - 6);
    p.setBrush(isSelectedCell ? c.accent : c.timelineCell);
    p.setPen(QPen(isSelectedCell ? c.accent : c.timelineCellBorder,
                  isSelectedCell ? 2 : 1));
    p.drawRoundedRect(rect, 2, 2);

    // Label only when it genuinely fits (elided when close).
    if (!cell.label.isEmpty() && rect.width() >= 28) {
      const QString text =
          fm.elidedText(cell.label, Qt::ElideRight, rect.width() - 8);
      if (!text.isEmpty()) {
        p.setPen(isSelectedCell ? c.textInverse : c.timelineCellText);
        p.drawText(rect.adjusted(4, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft,
                   text);
      }
    }
  }
}

void TimelineTrack::paintWaveform(QPainter &p) const {
  const auto &c     = OTTheme::ThemeManager::instance().colors();
  const int headerW = ModernTimeline::kHeaderWidth;
  const int mid     = height() / 2;
  const int half    = qMax(1, height() / 2 - 4);

  if (!m_hasWaveform) {
    // Honest empty state: no synthetic waveform.
    p.setPen(QPen(c.textSecondary, 1, Qt::DashLine));
    p.drawLine(headerW, mid, width(), mid);
    if (width() - headerW > 90) {
      p.setPen(c.textSecondary);
      p.drawText(QRect(headerW + 8, 0, width() - headerW - 16, height()),
                 Qt::AlignVCenter | Qt::AlignLeft, tr("no audio data"));
    }
    return;
  }

  // Faint centre line under the peaks.
  QColor centre = c.border;
  centre.setAlpha(120);
  p.setPen(centre);
  p.drawLine(headerW, mid, width(), mid);

  p.setPen(c.audioWave);
  const int peakCount = m_peaks.size();
  if (m_zoom >= 1.5) {
    // One bar per frame.
    const int barW       = qMax(1, qRound(m_zoom * 0.7));
    const int firstFrame = qMax(0, qFloor(m_scrollOffset / m_zoom));
    const int lastFrame  = qMin(
         peakCount - 1, qCeil((m_scrollOffset + width() - headerW) / m_zoom));
    for (int f = firstFrame; f <= lastFrame; ++f) {
      const float mn = qBound(-1.0f, m_peaks.at(f).first, 1.0f);
      const float mx = qBound(-1.0f, m_peaks.at(f).second, 1.0f);
      const int x    = frameToX(f) + qMax(0, (qRound(m_zoom) - barW) / 2);
      const int yTop = mid - qRound(mx * half);
      const int yBot = qMax(yTop + 1, mid - qRound(mn * half));
      p.fillRect(x, yTop, barW, yBot - yTop, c.audioWave);
    }
  } else {
    // Zoomed out: aggregate the frames falling into each pixel column.
    for (int x = headerW; x < width(); ++x) {
      const int f0 = frameAtX(x);
      const int f1 = qMax(f0, frameAtX(x + 1) - 1);
      if (f1 < 0 || f0 >= peakCount) continue;
      float mn = 1.0f, mx = -1.0f;
      for (int f = qMax(0, f0); f <= qMin(f1, peakCount - 1); ++f) {
        mn = qMin(mn, m_peaks.at(f).first);
        mx = qMax(mx, m_peaks.at(f).second);
      }
      if (mx < mn) continue;
      mn             = qBound(-1.0f, mn, 1.0f);
      mx             = qBound(-1.0f, mx, 1.0f);
      const int yTop = mid - qRound(mx * half);
      const int yBot = qMax(yTop + 1, mid - qRound(mn * half));
      p.drawLine(x, yTop, x, yBot);
    }
  }
}

void TimelineTrack::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  const auto &c     = OTTheme::ThemeManager::instance().colors();
  const int headerW = ModernTimeline::kHeaderWidth;

  p.fillRect(rect(), m_alternate ? c.timelineTrackAlt : c.timelineBg);

  // Content, clipped so cells/waveform slide under the label header.
  p.save();
  p.setClipRect(headerW, 0, width() - headerW, height());
  paintGrid(p);
  paintCells(p);
  if (m_type == TrackType::Audio) paintWaveform(p);

  // Selected frame column on the selected track.
  if (m_selected) {
    const int sx = frameToX(m_selectedFrame);
    p.fillRect(sx, 0, qMax(1, qRound(m_zoom)), height(), c.selected);
  }

  // Playhead across the track (halo first so it survives cell fills).
  const int px = frameToX(m_currentFrame);
  p.setPen(QPen(c.timelineBg, 4));
  p.drawLine(px, 0, px, height());
  p.setPen(QPen(c.playhead, 2));
  p.drawLine(px, 0, px, height());
  p.restore();

  // Label header (drawn last, above scrolled content).
  p.fillRect(0, 0, headerW, height(),
             m_selected ? c.bgActive : c.timelineHeaderBg);
  if (m_selected) p.fillRect(0, 0, 4, height(), c.accent);
  p.setPen(c.textPrimary);
  const QFontMetrics fm(font());
  p.drawText(QRect(8, 0, headerW - 12, height()),
             Qt::AlignVCenter | Qt::AlignLeft,
             fm.elidedText(m_name, Qt::ElideRight, headerW - 12));
  p.setPen(c.border);
  p.drawLine(headerW - 1, 0, headerW - 1, height());
  p.drawLine(0, height() - 1, width(), height() - 1);
}

}  // namespace OTModern
