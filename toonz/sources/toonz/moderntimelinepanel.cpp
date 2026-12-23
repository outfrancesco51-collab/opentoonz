#include "moderntimelinepanel.h"

#include "floatingpanelcommand.h"
#include "menubarcommandids.h"
#include "tapp.h"
#include "tsound.h"

#include "toonz/tframehandle.h"
#include "toonz/txshcell.h"
#include "toonz/txshcolumn.h"
#include "toonz/txshlevel.h"
#include "toonz/txshsoundcolumn.h"
#include "toonz/txsheet.h"
#include "toonz/txsheethandle.h"
#include "modern_timeline/moderntimeline.h"

#include <QSizePolicy>

namespace {

// Level name of a cell, or empty when the cell has no level. (The frame id
// is deliberately not shown: only the verified level-name API is used.)
QString cellLevelName(const TXshCell &cell) {
  if (!cell.m_level) return QString();
  return QString::fromStdWString(cell.m_level->getName()).trimmed();
}

// Reads the real exposures of one xsheet column: consecutive rows holding
// an equal cell (TXshCell::operator==) collapse into one TimelineCell
// labelled with the level name. `firstLevelName` receives the first
// non-empty level name found (for the track title).
QVector<OTModern::TimelineCell> readColumnCells(TXsheet *xsheet, int column,
                                                int frameCount,
                                                QString &firstLevelName) {
  QVector<OTModern::TimelineCell> cells;
  firstLevelName.clear();

  bool inRun   = false;
  int runStart = 0;
  TXshCell runCell;
  auto flushRun = [&](int endExclusive) {
    if (!inRun) return;
    OTModern::TimelineCell cell;
    cell.startFrame = runStart;
    cell.length     = endExclusive - runStart;
    cell.label      = cellLevelName(runCell);
    cells.append(cell);
    inRun = false;
  };

  for (int row = 0; row < frameCount; ++row) {
    const TXshCell cell = xsheet->getCell(row, column);
    if (cell.isEmpty()) {
      flushRun(row);
      continue;
    }
    if (firstLevelName.isEmpty()) firstLevelName = cellLevelName(cell);
    if (inRun && cell == runCell) continue;  // exposure continues
    flushRun(row);
    runCell  = cell;
    runStart = row;
    inRun    = true;
  }
  flushRun(frameCount);
  return cells;
}

// Real per-frame waveform peaks (min/max, channels merged) for a sound
// column, mapping samples proportionally onto timeline frames. Returns an
// empty vector when there is no usable audio (the widget then shows its
// honest "no audio data" state). Results are cached in `cache` under
// "column:sampleCount:frameCount".
OTModern::WaveformPeaks readColumnWaveform(
    QHash<QString, OTModern::WaveformPeaks> &cache, int columnIndex,
    TXshColumn *column, int frameCount) {
  if (!column || frameCount < 1) return {};
  TXshSoundColumn *soundColumn = column->getSoundColumn();
  if (!soundColumn) return {};
  TSoundTrackP track = soundColumn->getOverallSoundTrack();
  if (!track) return {};

  const qint64 sampleCount = static_cast<qint64>(track->getSampleCount());
  const int channelCount   = track->getChannelCount();
  if (sampleCount <= 0 || channelCount <= 0) return {};

  const QString key = QStringLiteral("%1:%2:%3")
                          .arg(columnIndex)
                          .arg(sampleCount)
                          .arg(frameCount);
  const auto cached = cache.constFind(key);
  if (cached != cache.constEnd()) return cached.value();

  OTModern::WaveformPeaks peaks;
  peaks.reserve(frameCount);
  const int channelsToMerge = qMin(channelCount, 2);  // LEFT / RIGHT
  for (int frame = 0; frame < frameCount; ++frame) {
    const qint64 s0 = static_cast<qint64>(frame) * sampleCount / frameCount;
    if (s0 >= sampleCount) {
      peaks.append(qMakePair(0.0f, 0.0f));
      continue;
    }
    qint64 s1 = static_cast<qint64>(frame + 1) * sampleCount / frameCount;
    if (s1 <= s0) s1 = s0 + 1;  // more frames than samples
    if (s1 > sampleCount) s1 = sampleCount;

    double mergedMin = 0.0;
    double mergedMax = 0.0;
    for (int ch = 0; ch < channelsToMerge; ++ch) {
      const TSound::Channel channel = (ch == 0) ? TSound::LEFT : TSound::RIGHT;
      double channelMin             = 0.0;
      double channelMax             = 0.0;
      track->getMinMaxPressure(static_cast<TINT32>(s0), static_cast<TINT32>(s1),
                               channel, channelMin, channelMax);
      if (ch == 0) {
        mergedMin = channelMin;
        mergedMax = channelMax;
      } else {
        mergedMin = qMin(mergedMin, channelMin);
        mergedMax = qMax(mergedMax, channelMax);
      }
    }
    if (mergedMax < mergedMin) qSwap(mergedMin, mergedMax);
    peaks.append(qMakePair(static_cast<float>(qBound(-1.0, mergedMin, 1.0)),
                           static_cast<float>(qBound(-1.0, mergedMax, 1.0))));
  }

  if (cache.size() >= 32) cache.clear();  // keep the cache bounded
  cache.insert(key, peaks);
  return peaks;
}

}  // namespace

//=============================================================================
// ModernTimelinePanel
//-----------------------------------------------------------------------------

ModernTimelinePanel::ModernTimelinePanel(QWidget *parent) : TPanel(parent) {
  m_timeline = new OTModern::ModernTimeline(this);
  setWidget(m_timeline);
  // Dock contract: the panel minimum must cover the timeline minimum
  // (ruler + 3 tracks + horizontal scrollbar) plus the dock title bar.
  // It used to be 160px against a 180px timeline, so the bottom of the
  // timeline was cut off when the dock shrank.
  // 18px title bar + 10px floating margin (subtracted again when
  // docked) + 10px slack, so the docked minimum really is
  // kMinimumHeight + 28 instead of exactly kMinimumHeight + 18.
  constexpr int kDockTitleHeight = 38;
  setMinimumSize(360,
                 OTModern::ModernTimeline::kMinimumHeight + kDockTitleHeight);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  resize(720, OTModern::ModernTimeline::kPreferredHeight + kDockTitleHeight);

  TApp *app = TApp::instance();
  connect(app->getCurrentFrame(), &TFrameHandle::frameSwitched, this,
          &ModernTimelinePanel::onFrameSwitched);
  connect(app->getCurrentXsheet(), &TXsheetHandle::xsheetSwitched, this,
          &ModernTimelinePanel::syncFromXsheet);
  connect(app->getCurrentXsheet(), &TXsheetHandle::xsheetChanged, this,
          &ModernTimelinePanel::syncFromXsheet);
  connect(m_timeline, &OTModern::ModernTimeline::currentFrameChanged, this,
          &ModernTimelinePanel::onTimelineSeek);

  syncFromXsheet();
}

//-----------------------------------------------------------------------------

void ModernTimelinePanel::syncFromXsheet() {
  TXsheet *xsheet = TApp::instance()->getCurrentXsheet()->getXsheet();
  m_syncing       = true;

  // Tracks are rebuilt from scratch; keep the user's place across rebuilds.
  const int previousSelectedTrack = m_timeline->selectedTrack();
  const int previousSelectedFrame = m_timeline->selectedFrame();
  const int previousScrollOffset  = m_timeline->scrollOffset();

  m_timeline->clearTracks();
  if (xsheet) {
    const int frameCount = qMax(1, xsheet->getFrameCount());
    m_timeline->setFrameCount(frameCount);
    const int columnCount = xsheet->getColumnCount();
    for (int i = 0; i < columnCount; ++i) {
      TXshColumn *column = xsheet->getColumn(i);
      if (!column) continue;
      using OTModern::TrackType;
      TrackType type   = TrackType::DrawingLevel;
      QString fallback = tr("Column %1").arg(i + 1);
      switch (column->getColumnType()) {
      case TXshColumn::eSoundType:
      case TXshColumn::eSoundTextType:
        type     = TrackType::Audio;
        fallback = tr("Audio %1").arg(i + 1);
        break;
      case TXshColumn::eZeraryFxType:
        type     = TrackType::FX;
        fallback = tr("FX %1").arg(i + 1);
        break;
      case TXshColumn::ePaletteType:
      case TXshColumn::eMeshType:
      case TXshColumn::eLevelType:
      default:
        break;
      }

      QString firstLevelName;
      const QVector<OTModern::TimelineCell> cells =
          readColumnCells(xsheet, i, frameCount, firstLevelName);
      const QString name = firstLevelName.isEmpty() ? fallback : firstLevelName;

      const int trackIndex = m_timeline->addTrack(type, name);
      m_timeline->setTrackCells(trackIndex, cells);
      if (type == TrackType::Audio) {
        // Empty peaks = no usable audio: the track shows "no audio data".
        m_timeline->setTrackWaveform(
            trackIndex,
            readColumnWaveform(m_waveformCache, i, column, frameCount));
      }
    }
  }

  m_timeline->setSelection(previousSelectedTrack, previousSelectedFrame);
  m_timeline->setScrollOffset(previousScrollOffset);
  m_timeline->setCurrentFrame(TApp::instance()->getCurrentFrame()->getFrame());
  m_syncing = false;
}

//-----------------------------------------------------------------------------

void ModernTimelinePanel::onFrameSwitched() {
  if (m_syncing) return;
  m_syncing = true;
  m_timeline->setCurrentFrame(TApp::instance()->getCurrentFrame()->getFrame());
  m_syncing = false;
}

//-----------------------------------------------------------------------------

void ModernTimelinePanel::onTimelineSeek(int frame) {
  if (m_syncing) return;
  TApp::instance()->getCurrentFrame()->setFrame(frame);
}

//=============================================================================
// Factory + floating-panel command (Windows > Modern Timeline)
//-----------------------------------------------------------------------------

class ModernTimelinePanelFactory final : public TPanelFactory {
public:
  ModernTimelinePanelFactory() : TPanelFactory("ModernTimeline") {}
  TPanel *createPanel(QWidget *parent) override {
    ModernTimelinePanel *panel = new ModernTimelinePanel(parent);
    panel->setObjectName(getPanelType());
    panel->setWindowTitle(QObject::tr("Modern Timeline"));
    panel->setMinimumSize(360, OTModern::ModernTimeline::kMinimumHeight + 28);
    return panel;
  }
  void initialize(TPanel *panel) override { Q_UNUSED(panel); }
} modernTimelinePanelFactory;

OpenFloatingPanel openModernTimelineCommand(MI_OpenModernTimeline,
                                            "ModernTimeline",
                                            QObject::tr("Modern Timeline"));
