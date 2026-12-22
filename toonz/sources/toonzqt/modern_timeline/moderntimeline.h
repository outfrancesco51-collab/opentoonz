#pragma once

/**
 * ModernTimeline – horizontal timeline widget for OpenToonz Next.
 *
 * Data model (fed by the host panel, e.g. from TXsheet):
 *  - one TimelineTrack per xsheet column;
 *  - drawing/FX tracks carry TimelineCell exposures (start, length, label);
 *  - audio tracks carry per-frame waveform peaks (min/max in [-1, 1]).
 *    An audio track without peaks is drawn honestly: centre line plus a
 *    "no audio data" label, never a synthetic waveform.
 *
 * Interaction: click a track to select + seek, drag to scrub, click/drag
 * the ruler to seek, Ctrl+wheel zooms (anchored at the cursor),
 * Shift+wheel / horizontal wheel and the bottom QScrollBar scroll
 * horizontally. Ruler and tracks share one pixel scroll offset, so the
 * playhead (drawn on ruler and tracks) always lines up.
 */

#include <QPair>
#include <QString>
#include <QVector>
#include <QWidget>
#include "tcommon.h"

#undef DVAPI
#ifdef TOONZQT_EXPORTS
#define DVAPI DV_EXPORT_API
#else
#define DVAPI DV_IMPORT_API
#endif

class QEvent;
class QScrollArea;
class QScrollBar;
class QVBoxLayout;

namespace OTModern {

class TimelineTrack;
class TimelineRuler;

enum class TrackType { DrawingLevel, Audio, Camera, FX, Marker };

// One exposure on a track: `length` consecutive frames showing the same
// cell, starting at `startFrame`. `label` is the level name (may be empty).
struct TimelineCell {
  int startFrame = 0;
  int length     = 1;
  QString label;
};

// Per-frame waveform peaks: (min, max) pressure, nominally in [-1, 1],
// index == timeline frame.
using WaveformPeaks = QVector<QPair<float, float>>;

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

  // Appends a track and returns its index (use it for the setters below).
  int addTrack(TrackType type, const QString &name);
  int trackCount() const { return m_tracks.size(); }
  void clearTracks();

  // Real cell exposures for a track (empty vector clears them).
  void setTrackCells(int index, const QVector<TimelineCell> &cells);
  QVector<TimelineCell> trackCells(int index) const;

  // Real per-frame waveform peaks for an audio track. An empty vector
  // clears the waveform (hasWaveform becomes false).
  void setTrackWaveform(int index, const WaveformPeaks &peaks);
  bool trackHasWaveform(int index) const;

  double zoom() const { return m_zoom; }
  void setZoom(double pxPerFrame);  // clamped 0.25..64, Ctrl+wheel

  // Shared horizontal scroll offset in pixels (ruler + tracks + scrollbar).
  int scrollOffset() const { return m_scrollOffset; }
  void setScrollOffset(int offsetPx);

  // Selection: -1 track means "no track selected".
  int selectedTrack() const { return m_selectedTrack; }
  int selectedFrame() const { return m_selectedFrame; }
  // Restores a selection without seeking or emitting signals (used by the
  // host panel across track rebuilds).
  void setSelection(int track, int frame);

  static constexpr int kHeaderWidth = 120;  // label column, shared ruler/track
  // Layout contract (the dock must never squeeze these away: the panel
  // minimum height is derived from kMinimumHeight, see
  // moderntimelinepanel.cpp). Tracks beyond the visible area scroll
  // vertically instead of being clipped at the bottom of the dock.
  static constexpr int kRulerHeight     = 30;
  static constexpr int kTrackHeight     = 30;
  static constexpr int kAudioTrackHeight = 52;
  static constexpr int kScrollBarHeight = 14;
  static constexpr int kMinVisibleTracks = 3;
  static constexpr int kMinimumHeight =
      kRulerHeight + kMinVisibleTracks * kTrackHeight + kScrollBarHeight;
  static constexpr int kPreferredHeight = 272;

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

signals:
  void currentFrameChanged(int frame);
  void frameCountChanged(int count);
  void trackAdded(int index);
  void selectionChanged();
  // User clicked/scrubbed a cell position (also emitted for header clicks,
  // with the current frame). Seeking itself goes through currentFrameChanged.
  void cellSelected(int track, int frame);
  void zoomChanged(double pxPerFrame);
  void scrollOffsetChanged(int offsetPx);

protected:
  void resizeEvent(QResizeEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;
  // Ctrl+wheel zoom / Shift+wheel horizontal scroll must win over the
  // vertical track scroll area; plain vertical wheel is left to it.
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  int maxScrollOffset() const;
  void updateTracksMinimumHeight();
  bool handleWheel(QWheelEvent *event);  // true when consumed
  void updateScrollBar();
  void applySelectionToTracks();
  void selectAndSeek(int track, int frame);
  void selectTrackOnly(int track);
  int frameAtX(int x) const;

  int m_frameCount    = 120;
  int m_currentFrame  = 0;
  double m_zoom       = 1.0;  // pixels per frame
  int m_scrollOffset  = 0;    // pixels, shared by ruler and tracks
  int m_selectedTrack = -1;
  int m_selectedFrame = 0;
  bool m_scrubbing    = false;
  int m_scrubTrack    = -1;  // -1 = ruler scrub

  QVBoxLayout *m_mainLayout   = nullptr;
  TimelineRuler *m_ruler      = nullptr;
  QScrollArea *m_tracksScroll = nullptr;
  QWidget *m_tracksContainer  = nullptr;
  QVBoxLayout *m_tracksLayout = nullptr;
  QScrollBar *m_scrollBar     = nullptr;

  QVector<TimelineTrack *> m_tracks;
};

// ---------- Ruler ----------

class DVAPI TimelineRuler : public QWidget {
  Q_OBJECT
public:
  explicit TimelineRuler(QWidget *parent = nullptr);
  void setFrameCount(int count);
  void setZoom(double zoom);
  void setCurrentFrame(int frame);
  void setScrollOffset(int offsetPx);

signals:
  void pressed(int frame);
  void scrubbed(int frame);
  void released();

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;

private:
  int frameAtX(int x) const;

  int m_frameCount   = 120;
  double m_zoom      = 1.0;
  int m_currentFrame = 0;
  int m_scrollOffset = 0;
};

// ---------- Track ----------

class DVAPI TimelineTrack : public QWidget {
  Q_OBJECT
public:
  explicit TimelineTrack(TrackType type, const QString &name,
                         QWidget *parent = nullptr);

  TrackType type() const { return m_type; }
  QString name() const { return m_name; }

  void setFrameCount(int count);
  void setZoom(double zoom);
  void setCurrentFrame(int frame);
  void setScrollOffset(int offsetPx);
  void setSelection(bool trackSelected, int selectedFrame);
  void setAlternateRow(bool alternate);  // zebra row, set by the host

  void setCells(const QVector<TimelineCell> &cells);
  const QVector<TimelineCell> &cells() const { return m_cells; }

  void setWaveform(const WaveformPeaks &peaks);
  bool hasWaveform() const { return m_hasWaveform; }
  const WaveformPeaks &waveform() const { return m_peaks; }

signals:
  // inHeader: click landed on the label column (select only, no seek).
  void pressed(int frame, bool inHeader);
  void scrubbed(int frame);
  void released();

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;

private:
  int frameAtX(int x) const;
  int frameToX(int frame) const;
  void paintGrid(QPainter &p) const;
  void paintCells(QPainter &p) const;
  void paintWaveform(QPainter &p) const;

  TrackType m_type;
  QString m_name;
  int m_frameCount    = 120;
  double m_zoom       = 1.0;
  int m_currentFrame  = 0;
  int m_scrollOffset  = 0;
  bool m_selected     = false;
  bool m_alternate    = false;
  int m_selectedFrame = 0;

  QVector<TimelineCell> m_cells;
  WaveformPeaks m_peaks;
  bool m_hasWaveform = false;
};

}  // namespace OTModern
