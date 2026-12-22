#pragma once

#ifndef MODERNTIMELINEPANEL_H
#define MODERNTIMELINEPANEL_H

#include "pane.h"

namespace OTModern {
class ModernTimeline;
}

// Host panel for the OpenToonz Next ModernTimeline widget.
// Registered with TPanelFactory as "ModernTimeline", docked by default in
// the Xsheet room and openable from Windows > Modern Timeline.
// Binding (adapter): frame count + one track per TXsheet column (type mapped
// from TXshColumn::ColumnType), playhead follows TFrameHandle, clicking the
// timeline seeks the scene frame. Cell contents/waveforms are not drawn yet.
class ModernTimelinePanel final : public TPanel {
  Q_OBJECT

  OTModern::ModernTimeline *m_timeline;
  bool m_syncing = false;  // guards playhead <-> frame-handle feedback

public:
  explicit ModernTimelinePanel(QWidget *parent);

protected slots:
  void syncFromXsheet();
  void onFrameSwitched();
  void onTimelineSeek(int frame);
};

#endif
