#pragma once

/**
 * ModernTimeline – new horizontal timeline widget for OpenToonz Next.
 *
 * Goals:
 *  - Clean, high-DPI friendly horizontal timeline
 *  - Native support for drawing levels + audio tracks side by side
 *  - Ready for volume automation, waveforms, keyframes and playhead
 *  - Will eventually replace / coexist with the classic Xsheet view
 *
 * This is currently a stub. The real implementation will grow in subsequent commits.
 */

#include <QWidget>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVector>
#include "tcommon.h"

#undef DVAPI
#ifdef TOONZQT_EXPORTS
#define DVAPI DV_EXPORT_API
#else
#define DVAPI DV_IMPORT_API
#endif

namespace OTModern {

class TimelineTrack;
class TimelineRuler;
class TimelinePlayhead;

enum class TrackType {
  DrawingLevel,
  Audio,
  Camera,
  FX,
  Marker
};

class DVAPI ModernTimeline : public QWidget {
  Q_OBJECT
  Q_PROPERTY(int frameCount READ frameCount WRITE setFrameCount)
  Q_PROPERTY(int currentFrame READ currentFrame WRITE setCurrentFrame)

public:
  explicit ModernTimeline(QWidget *parent = nullptr);
  ~ModernTimeline() override;

  int frameCount() const { return m_frameCount; }
  void setFrameCount(int count);

  int currentFrame() const { return m_currentFrame; }
  void setCurrentFrame(int frame);

  void addTrack(TrackType type, const QString &name);
  double zoom() const { return m_zoom; }
  void setZoom(double pxPerFrame);  // clamped 0.25..64, Ctrl+Wheel
  static constexpr int kHeaderWidth = 120;  // label column, shared ruler/track
  void clearTracks();

  // Future: zoom, scroll-to-frame, selection, audio waveform data, etc.

signals:
  void currentFrameChanged(int frame);
  void frameCountChanged(int count);
  void trackAdded(int index);
  void selectionChanged();
  void zoomChanged(double pxPerFrame);

protected:
  void paintEvent(QPaintEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;

private:
  void rebuildLayout();
  void updatePlayhead();

  int m_frameCount   = 120;
  int m_currentFrame = 0;
  double m_zoom      = 1.0;   // pixels per frame

  QVBoxLayout *m_mainLayout   = nullptr;
  TimelineRuler *m_ruler      = nullptr;
  QWidget *m_tracksContainer  = nullptr;
  QVBoxLayout *m_tracksLayout = nullptr;

  QVector<TimelineTrack *> m_tracks;
};

// ---------- Supporting classes (stubs) ----------

class DVAPI TimelineRuler : public QWidget {
  Q_OBJECT
public:
  explicit TimelineRuler(QWidget *parent = nullptr);
  void setFrameCount(int count);
  void setZoom(double zoom);
  void setCurrentFrame(int frame);

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  int m_frameCount = 120;
  double m_zoom    = 1.0;
  int m_currentFrame = 0;
};

class DVAPI TimelineTrack : public QWidget {
  Q_OBJECT
public:
  explicit TimelineTrack(TrackType type, const QString &name, QWidget *parent = nullptr);

  TrackType type() const { return m_type; }
  QString name() const { return m_name; }

  void setFrameCount(int count);
  void setZoom(double zoom);

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  TrackType m_type;
  QString m_name;
  int m_frameCount = 120;
  double m_zoom    = 1.0;
};

} // namespace OTModern
