#include "moderntimeline.h"

#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QtMath>
#include "../theme/thememanager.h"

namespace OTModern {

// ---------------------------------------------------------------
// ModernTimeline
// ---------------------------------------------------------------

ModernTimeline::ModernTimeline(QWidget *parent) : QWidget(parent) {
  setObjectName("ModernTimeline");
  setMinimumHeight(180);

  m_mainLayout = new QVBoxLayout(this);
  m_mainLayout->setContentsMargins(0, 0, 0, 0);
  m_mainLayout->setSpacing(0);

  m_ruler = new TimelineRuler(this);
  m_ruler->setFixedHeight(28);
  m_mainLayout->addWidget(m_ruler);

  m_tracksContainer = new QWidget(this);
  m_tracksContainer->setObjectName("ModernTimelineTracks");
  m_tracksLayout = new QVBoxLayout(m_tracksContainer);
  m_tracksLayout->setContentsMargins(0, 0, 0, 0);
  m_tracksLayout->setSpacing(0);
  m_mainLayout->addWidget(m_tracksContainer, 1);

  connect(&OTTheme::ThemeManager::instance(),
          &OTTheme::ThemeManager::themeChanged, this,
          [this](OTTheme::ThemeId) { update(); });

  // Demo tracks so the widget is already useful for visual testing
  addTrack(TrackType::DrawingLevel, "Level 1");
  addTrack(TrackType::DrawingLevel, "Level 2");
  addTrack(TrackType::Audio, "Audio 1");
  addTrack(TrackType::Audio, "Audio 2");
}

ModernTimeline::~ModernTimeline() = default;

void ModernTimeline::setFrameCount(int count) {
  if (count < 1) count = 1;
  if (m_frameCount == count) return;
  m_frameCount = count;
  m_ruler->setFrameCount(count);
  for (auto *t : m_tracks) t->setFrameCount(count);
  emit frameCountChanged(count);
  update();
}

void ModernTimeline::setCurrentFrame(int frame) {
  frame = qBound(0, frame, m_frameCount - 1);
  if (m_currentFrame == frame) return;
  m_currentFrame = frame;
  m_ruler->setCurrentFrame(frame);
  emit currentFrameChanged(frame);
  update();
}

void ModernTimeline::addTrack(TrackType type, const QString &name) {
  auto *track = new TimelineTrack(type, name, m_tracksContainer);
  track->setFrameCount(m_frameCount);
  track->setZoom(m_zoom);
  m_tracks.append(track);
  m_tracksLayout->addWidget(track);
  emit trackAdded(m_tracks.size() - 1);
}

void ModernTimeline::setZoom(double pxPerFrame) {
  pxPerFrame = qBound(0.25, pxPerFrame, 64.0);
  if (qFuzzyCompare(m_zoom, pxPerFrame)) return;
  m_zoom = pxPerFrame;
  m_ruler->setZoom(m_zoom);
  for (auto *t : m_tracks) t->setZoom(m_zoom);
  emit zoomChanged(m_zoom);
  update();
}

void ModernTimeline::clearTracks() {
  for (auto *t : m_tracks) {
    m_tracksLayout->removeWidget(t);
    t->deleteLater();
  }
  m_tracks.clear();
}

void ModernTimeline::paintEvent(QPaintEvent *) {
  // Background is handled by stylesheet / children
}

void ModernTimeline::resizeEvent(QResizeEvent *e) {
  QWidget::resizeEvent(e);
  // Future: recalculate zoom or visible range
}

void ModernTimeline::mousePressEvent(QMouseEvent *e) {
  // Simple click-to-seek on the ruler area for now
  if (e->pos().y() < m_ruler->height()) {
    int frame = static_cast<int>((e->pos().x() - kHeaderWidth) / m_zoom);
    setCurrentFrame(frame);
  }
  QWidget::mousePressEvent(e);
}

void ModernTimeline::mouseMoveEvent(QMouseEvent *e) {
  if (e->buttons() & Qt::LeftButton) {
    if (e->pos().y() < m_ruler->height()) {
      int frame = static_cast<int>((e->pos().x() - kHeaderWidth) / m_zoom);
      setCurrentFrame(frame);
    }
  }
  QWidget::mouseMoveEvent(e);
}

void ModernTimeline::wheelEvent(QWheelEvent *e) {
  if (e->modifiers() & Qt::ControlModifier) {
    setZoom(m_zoom * (e->angleDelta().y() > 0 ? 1.25 : 0.8));
    e->accept();
    return;
  }
  QWidget::wheelEvent(e);
}

void ModernTimeline::rebuildLayout() {
  // Placeholder for more complex layout logic
}

void ModernTimeline::updatePlayhead() {
  // Placeholder
}

// ---------------------------------------------------------------
// TimelineRuler
// ---------------------------------------------------------------

TimelineRuler::TimelineRuler(QWidget *parent) : QWidget(parent) {
  setObjectName("ModernTimelineHeader");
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

void TimelineRuler::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, false);

  // Background comes from stylesheet, we only draw ticks + playhead
  const auto &c = OTTheme::ThemeManager::instance().colors();
  p.setPen(c.textSecondary);

  const int majorEvery = 10;
  for (int f = 0; f < m_frameCount; ++f) {
    int x = ModernTimeline::kHeaderWidth + static_cast<int>(f * m_zoom);
    if (x > width()) break;

    if (f % majorEvery == 0) {
      p.drawLine(x, height() - 14, x, height() - 2);
      p.drawText(x + 3, height() - 16, QString::number(f));
    } else {
      p.drawLine(x, height() - 8, x, height() - 2);
    }
  }

  // Playhead
  int px = ModernTimeline::kHeaderWidth +
           static_cast<int>(m_currentFrame * m_zoom);
  p.setPen(QPen(c.accent, 2));
  p.drawLine(px, 0, px, height());
}

// ---------------------------------------------------------------
// TimelineTrack
// ---------------------------------------------------------------

TimelineTrack::TimelineTrack(TrackType type, const QString &name, QWidget *parent)
    : QWidget(parent), m_type(type), m_name(name) {
  setObjectName("ModernTimelineTrack");
  setFixedHeight(type == TrackType::Audio ? 48 : 28);
}

void TimelineTrack::setFrameCount(int count) {
  m_frameCount = count;
  update();
}

void TimelineTrack::setZoom(double zoom) {
  m_zoom = zoom;
  update();
}

void TimelineTrack::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);

  // Left label area
  const auto &c = OTTheme::ThemeManager::instance().colors();
  const int labelWidth = ModernTimeline::kHeaderWidth;
  p.fillRect(0, 0, labelWidth, height(), c.bgElevated);
  p.setPen(c.textPrimary);
  p.drawText(QRect(8, 0, labelWidth - 12, height()),
             Qt::AlignVCenter | Qt::AlignLeft, m_name);

  // Track content
  if (m_type == TrackType::Audio) {
    // Simple placeholder waveform
    p.setPen(c.audioWave);
    int mid = height() / 2;
    for (int x = labelWidth; x < width(); x += 3) {
      // Deterministic placeholder (no qrand flicker between repaints).
      const double v = qSin(x * 0.11) * 0.6 + qSin(x * 0.031 + 1.7) * 0.4;
      int h = static_cast<int>(qAbs(v) * (height() / 3)) + 2;
      p.drawLine(x, mid - h, x, mid + h);
    }
  } else {
    // Drawing level – simple cell blocks placeholder
    p.setPen(Qt::NoPen);
    p.setBrush(c.selected);
    for (int f = 0; f < m_frameCount; f += 6) {
      int x = labelWidth + static_cast<int>(f * m_zoom);
      if (x > width()) break;
      p.drawRoundedRect(x + 1, 4, static_cast<int>(5 * m_zoom) - 2, height() - 8, 2, 2);
    }
  }
}

} // namespace OTModern
