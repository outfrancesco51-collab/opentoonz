#pragma once

#ifndef MODERNTIMELINEPANEL_H
#define MODERNTIMELINEPANEL_H

#include <QHash>
#include <QPair>
#include <QString>
#include <QVector>

#include "pane.h"

namespace OTModern {
class ModernTimeline;
}

// Host panel for the OpenToonz Next ModernTimeline widget.
// Registered with TPanelFactory as "ModernTimeline", docked by default in
// the Xsheet room and openable from Windows > Modern Timeline.
// Binding (adapter): frame count + one track per TXsheet column (type mapped
// from TXshColumn::ColumnType), real cell exposures read from
// TXsheet::getCell (consecutive equal cells grouped, labelled with the
// level name), real per-frame waveform peaks for sound columns
// (TXshSoundColumn::getOverallSoundTrack + TSoundTrack::getMinMaxPressure,
// cached per column/sample-count/frame-count), playhead follows
// TFrameHandle, clicking/scrubbing the timeline seeks the scene frame.
class ModernTimelinePanel final : public TPanel {
  Q_OBJECT

  OTModern::ModernTimeline *m_timeline;
  bool m_syncing = false;  // guards playhead <-> frame-handle feedback

  // Waveform peaks cache, key "column:sampleCount:frameCount". Peaks are
  // recomputed when any of those change; an in-place audio edit keeping the
  // exact same sample count would serve stale peaks until the frame count
  // or column changes (accepted, bounded by the size cap in the .cpp).
  QHash<QString, QVector<QPair<float, float>>> m_waveformCache;

public:
  explicit ModernTimelinePanel(QWidget *parent);

protected slots:
  void syncFromXsheet();
  void onFrameSwitched();
  void onTimelineSeek(int frame);
};

#endif
