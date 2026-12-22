#include "moderntimelinepanel.h"

#include "floatingpanelcommand.h"
#include "menubarcommandids.h"
#include "tapp.h"

#include "toonz/tframehandle.h"
#include "toonz/txshcolumn.h"
#include "toonz/txsheet.h"
#include "toonz/txsheethandle.h"
#include "toonzqt/modern_timeline/moderntimeline.h"

//=============================================================================
// ModernTimelinePanel
//-----------------------------------------------------------------------------

ModernTimelinePanel::ModernTimelinePanel(QWidget *parent) : TPanel(parent) {
  m_timeline = new OTModern::ModernTimeline(this);
  setWidget(m_timeline);
  resize(700, 260);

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
  m_timeline->clearTracks();
  if (xsheet) {
    m_timeline->setFrameCount(qMax(1, xsheet->getFrameCount()));
    const int columnCount = xsheet->getColumnCount();
    for (int i = 0; i < columnCount; ++i) {
      TXshColumn *column = xsheet->getColumn(i);
      if (!column) continue;
      using OTModern::TrackType;
      TrackType type = TrackType::DrawingLevel;
      QString name   = tr("Column %1").arg(i + 1);
      switch (column->getColumnType()) {
      case TXshColumn::eSoundType:
      case TXshColumn::eSoundTextType:
        type = TrackType::Audio;
        name = tr("Audio %1").arg(i + 1);
        break;
      case TXshColumn::eZeraryFxType:
        type = TrackType::FX;
        name = tr("FX %1").arg(i + 1);
        break;
      case TXshColumn::ePaletteType:
      case TXshColumn::eMeshType:
      case TXshColumn::eLevelType:
      default:
        break;
      }
      m_timeline->addTrack(type, name);
    }
  }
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
    panel->setMinimumSize(320, 160);
    return panel;
  }
  void initialize(TPanel *panel) override { Q_UNUSED(panel); }
} modernTimelinePanelFactory;

OpenFloatingPanel openModernTimelineCommand(MI_OpenModernTimeline,
                                            "ModernTimeline",
                                            QObject::tr("Modern Timeline"));
