#include "thememanager.h"

#include <QApplication>
#include <QSettings>
#include <QStyle>

namespace OTTheme {

// Tahoma2D-inspired themes: flat neutral-grey surfaces, hairline borders,
// ONE accent (blue) used for selection, focus and the playhead. Semantic
// colours stay muted so the accent is the only saturated signal in the UI.
ColorTokens darkTokens() {
  ColorTokens t;
  t.bgDeep     = QColor("#262626");
  t.bgBase     = QColor("#2e2e2e");
  t.bgElevated = QColor("#3a3a3a");
  t.bgHover    = QColor("#454545");
  t.bgActive   = QColor("#505050");

  t.surface  = QColor("#333333");
  t.surface2 = QColor("#3d3d3d");

  t.border       = QColor("#1c1c1c");
  t.borderStrong = QColor("#5c5c5c");

  t.textPrimary   = QColor("#f0f0f0");
  t.textSecondary = QColor("#c4c4c4");
  t.textDisabled  = QColor("#8a8a8a");
  t.textInverse   = QColor("#0d1b24");  // on accent fills

  t.accent      = QColor("#4da3d8");
  t.accentHover = QColor("#6db6e4");
  t.accentMuted = QColor("#2f6f99");

  t.success = t.accent;
  t.warning = QColor("#d8a24d");
  t.error   = QColor("#d86a6a");
  t.info    = t.accent;

  t.audioWave = QColor("#9fc6de");
  t.keyframe  = t.accent;
  t.selected  = QColor(77, 163, 216, 72);

  t.timelineBg         = QColor("#2b2b2b");
  t.timelineTrackAlt   = QColor("#313131");
  t.timelineHeaderBg   = QColor("#3a3a3a");
  t.timelineGrid       = QColor("#454545");
  t.timelineGridMajor  = QColor("#5c5c5c");
  t.timelineCell       = QColor("#4a5a66");
  t.timelineCellBorder = QColor("#7d97a8");
  t.timelineCellText   = QColor("#ffffff");
  t.playhead           = t.accent;
  t.xsheetBg           = QColor("#2b2b2b");
  t.xsheetHeaderBg     = QColor("#3a3a3a");
  t.xsheetGrid         = QColor("#4d4d4d");
  return t;
}

ColorTokens lightTokens() {
  ColorTokens t;
  t.bgDeep     = QColor("#dcdcdc");
  t.bgBase     = QColor("#e8e8e8");
  t.bgElevated = QColor("#f4f4f4");
  t.bgHover    = QColor("#d4d4d4");
  t.bgActive   = QColor("#c2c2c2");

  t.surface  = QColor("#eeeeee");
  t.surface2 = QColor("#f7f7f7");

  t.border       = QColor("#b8b8b8");
  t.borderStrong = QColor("#8f8f8f");

  t.textPrimary   = QColor("#1e1e1e");
  t.textSecondary = QColor("#4d4d4d");
  t.textDisabled  = QColor("#7a7a7a");
  t.textInverse   = QColor("#ffffff");

  t.accent      = QColor("#1f6fa8");
  t.accentHover = QColor("#2a84c4");
  t.accentMuted = QColor("#185a89");

  t.success = t.accent;
  t.warning = QColor("#9a6a14");
  t.error   = QColor("#b03a3a");
  t.info    = t.accent;

  t.audioWave = QColor("#2a6b96");
  t.keyframe  = t.accent;
  t.selected  = QColor(31, 111, 168, 56);

  t.timelineBg         = QColor("#f2f2f2");
  t.timelineTrackAlt   = QColor("#e6e6e6");
  t.timelineHeaderBg   = QColor("#dcdcdc");
  t.timelineGrid       = QColor("#c9c9c9");
  t.timelineGridMajor  = QColor("#a6a6a6");
  t.timelineCell       = QColor("#b9d2e4");
  t.timelineCellBorder = QColor("#5b87a6");
  t.timelineCellText   = QColor("#16303f");
  t.playhead           = t.accent;
  t.xsheetBg           = QColor("#f7f7f7");
  t.xsheetHeaderBg     = QColor("#dcdcdc");
  t.xsheetGrid         = QColor("#c2c2c2");
  return t;
}

ColorTokens highContrastTokens() {
  ColorTokens t        = darkTokens();
  t.bgDeep             = QColor("#000000");
  t.bgBase             = QColor("#101010");
  t.surface            = QColor("#181818");
  t.textPrimary        = QColor("#ffffff");
  t.textSecondary      = QColor("#e8e8e8");
  t.border             = QColor("#9a9a9a");
  t.borderStrong       = QColor("#ffffff");
  t.accent             = QColor("#66ccff");
  t.playhead           = t.accent;
  t.keyframe           = t.accent;
  t.timelineBg         = QColor("#101010");
  t.timelineTrackAlt   = QColor("#1e1e1e");
  t.timelineHeaderBg   = QColor("#262626");
  t.timelineGrid       = QColor("#6a6a6a");
  t.timelineGridMajor  = QColor("#bdbdbd");
  t.timelineCell       = QColor("#1f4d66");
  t.timelineCellBorder = QColor("#66ccff");
  t.timelineCellText   = QColor("#ffffff");
  t.xsheetBg           = QColor("#101010");
  t.xsheetHeaderBg     = QColor("#262626");
  t.xsheetGrid         = QColor("#8a8a8a");
  return t;
}

ThemeManager &ThemeManager::instance() {
  static ThemeManager inst;
  return inst;
}

ThemeManager::ThemeManager(QObject *parent) : QObject(parent) {
  loadTokens(ThemeId::Dark);
}

QString ThemeManager::themeName(ThemeId id) {
  switch (id) {
  case ThemeId::Light:
    return QStringLiteral("light");
  case ThemeId::HighContrast:
    return QStringLiteral("high-contrast");
  case ThemeId::Dark:
  default:
    return QStringLiteral("dark");
  }
}

ThemeId ThemeManager::themeFromName(const QString &name, ThemeId fallback) {
  const QString n = name.trimmed().toLower();
  if (n == "dark") return ThemeId::Dark;
  if (n == "light") return ThemeId::Light;
  if (n == "high-contrast" || n == "highcontrast" || n == "contrast")
    return ThemeId::HighContrast;
  return fallback;
}

ThemeId ThemeManager::persistedTheme() {
  // OPENTOONZ_THEME=dark|light|high-contrast wins (useful for QA/CI shots).
  const QString env = qEnvironmentVariable("OPENTOONZ_THEME");
  if (!env.isEmpty()) return themeFromName(env, ThemeId::Dark);
  QSettings settings(QStringLiteral("OpenToonzNext"),
                     QStringLiteral("OpenToonz"));
  return themeFromName(
      settings.value(QStringLiteral("ui/theme"), QStringLiteral("dark"))
          .toString(),
      ThemeId::Dark);
}

void ThemeManager::setTheme(ThemeId id) {
  const bool changed = (id != m_currentTheme);
  m_currentTheme     = id;
  loadTokens(id);
  applyToApplication();  // always: first Dark call must install the QSS
  QSettings settings(QStringLiteral("OpenToonzNext"),
                     QStringLiteral("OpenToonz"));
  settings.setValue(QStringLiteral("ui/theme"), themeName(id));
  if (changed) emit themeChanged(id);
}

void ThemeManager::cycleTheme() {
  switch (m_currentTheme) {
  case ThemeId::Dark:
    setTheme(ThemeId::Light);
    break;
  case ThemeId::Light:
    setTheme(ThemeId::HighContrast);
    break;
  case ThemeId::HighContrast:
  default:
    setTheme(ThemeId::Dark);
    break;
  }
}

void ThemeManager::loadTokens(ThemeId id) {
  switch (id) {
  case ThemeId::Light:
    m_colors = lightTokens();
    break;
  case ThemeId::HighContrast:
    m_colors = highContrastTokens();
    break;
  case ThemeId::Dark:
  default:
    m_colors = darkTokens();
    break;
  }
}

void ThemeManager::applyToApplication() {
  if (!qApp) return;
  const QString modern = generateStyleSheet();
  qApp->setStyleSheet(m_baseStyleSheet.isEmpty()
                          ? modern
                          : m_baseStyleSheet + QLatin1Char('\n') + modern);
}

QString ThemeManager::generateStyleSheet() const {
  const auto &c = m_colors;
  const auto &s = m_spacing;
  const auto &r = m_radius;

  // Very expanded starter stylesheet for OpenToonz Next
  return QString(R"(
/* ===== OpenToonz Next – Modern Theme ===== */

QWidget {
  background-color: %1;
  color: %2;
  font-size: 13px;
  selection-background-color: %3;
  selection-color: %2;
}

QMainWindow, QDialog {
  background-color: %4;
}

/* ---------- Panels / Dock ---------- */
QDockWidget {
  background-color: %5;
  border: 1px solid %6;
  titlebar-close-icon: none;
  titlebar-normal-icon: none;
}
QDockWidget::title {
  background-color: %7;
  padding: 4px 8px;
  border-bottom: 1px solid %6;
  text-align: left;
}
QDockWidget::close-button, QDockWidget::float-button {
  background: transparent;
  border: none;
  padding: 2px;
}

QFrame {
  border-color: %6;
}

/* ---------- Menu & Tool bars ---------- */
QMenuBar {
  background-color: %5;
  border-bottom: 1px solid %6;
  spacing: 2px;
}
QMenuBar::item {
  background: transparent;
  padding: 6px 10px;
  border-radius: %8px;
}
QMenuBar::item:selected {
  background-color: %9;
}
QMenu {
  background-color: %5;
  border: 1px solid %6;
  padding: 4px;
}
QMenu::item {
  padding: 6px 24px 6px 12px;
  border-radius: 4px;
}
QMenu::item:selected {
  background-color: %9;
}
QMenu::separator {
  height: 1px;
  background: %6;
  margin: 4px 8px;
}

QToolBar {
  background-color: %5;
  border: none;
  border-bottom: 1px solid %6;
  spacing: 4px;
  padding: 4px;
}
QToolButton {
  background-color: transparent;
  border: 1px solid transparent;
  border-radius: 4px;
  padding: 4px;
}
QToolButton:hover {
  background-color: %9;
  border-color: %6;
}
QToolButton:pressed, QToolButton:checked {
  background-color: %10;
}

/* ---------- Buttons ---------- */
QPushButton {
  background-color: %7;
  color: %2;
  border: 1px solid %6;
  border-radius: %8px;
  padding: 5px 14px;
  min-height: 24px;
}
QPushButton:hover {
  background-color: %9;
  border-color: %11;
}
QPushButton:pressed {
  background-color: %10;
}
QPushButton:disabled {
  color: %12;
  background-color: %5;
}
QPushButton[primary="true"], QPushButton#primaryButton {
  background-color: %13;
  color: %14;
  border-color: %13;
}
QPushButton[primary="true"]:hover {
  background-color: %15;
}

/* ---------- Tabs ---------- */
QTabWidget::pane {
  border: 1px solid %6;
  background-color: %5;
}
QTabBar::tab {
  background-color: %7;
  color: %16;
  border: 1px solid %6;
  border-bottom: none;
  padding: 5px 14px;
  margin-right: 1px;
  border-radius: 0;
}
QTabBar::tab:selected {
  background-color: %5;
  color: %2;
  border-bottom: 2px solid %13;
}
QTabBar::tab:hover:!selected {
  background-color: %9;
}

/* ---------- Scrollbars ---------- */
QScrollBar:vertical {
  background: %5;
  width: 12px;
  margin: 0;
}
QScrollBar::handle:vertical {
  background: %11;
  border-radius: 2px;
  min-height: 30px;
}
QScrollBar::handle:vertical:hover {
  background: %13;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
  height: 0;
}
QScrollBar:horizontal {
  background: %5;
  height: 12px;
}
QScrollBar::handle:horizontal {
  background: %11;
  border-radius: 2px;
  min-width: 30px;
}
QScrollBar::handle:horizontal:hover {
  background: %13;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
  width: 0;
}

/* ---------- Inputs ---------- */
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTextEdit, QPlainTextEdit {
  background-color: %4;
  color: %2;
  border: 1px solid %6;
  border-radius: 4px;
  padding: 4px 8px;
  selection-background-color: %3;
}
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
  border-color: %13;
}
QComboBox::drop-down {
  border: none;
  width: 20px;
}
QComboBox QAbstractItemView {
  background-color: %5;
  border: 1px solid %6;
  selection-background-color: %9;
}

/* ---------- Sliders ---------- */
QSlider::groove:horizontal {
  height: 4px;
  background: %6;
  border-radius: 2px;
}
QSlider::handle:horizontal {
  background: %13;
  width: 14px;
  height: 14px;
  margin: -5px 0;
  border-radius: 7px;
}
QSlider::sub-page:horizontal {
  background: %13;
  border-radius: 2px;
}

/* ---------- Tree / List / Table ---------- */
QTreeView, QListView, QTableView {
  background-color: %5;
  alternate-background-color: %7;
  border: 1px solid %6;
  outline: none;
}
QTreeView::item:selected, QListView::item:selected, QTableView::item:selected {
  background-color: %3;
  color: %2;
}
QHeaderView::section {
  background-color: %7;
  color: %16;
  padding: 6px;
  border: none;
  border-right: 1px solid %6;
  border-bottom: 1px solid %6;
}

/* ---------- Status bar ---------- */
QStatusBar {
  background-color: %5;
  border-top: 1px solid %6;
  color: %16;
}

/* ---------- Tooltips ---------- */
QToolTip {
  background-color: %7;
  color: %2;
  border: 1px solid %6;
  padding: 4px 8px;
  border-radius: 4px;
}

/* ---------- Timeline / Xsheet (ModernTimeline panel) ---------- */
/* The dock and the widget used to share the object name "ModernTimeline";
   the widget is now "ModernTimelineWidget", both names are styled so a
   saved layout from an older build still looks right. */
QDockWidget#ModernTimeline {
  background-color: %19;
}
#ModernTimeline, #ModernTimelineWidget, #ModernTimelineTracks {
  background-color: %19;
  color: %2;
}
#ModernTimelineHeader {
  background-color: %20;
  border-bottom: 1px solid %6;
}
#ModernTimelineTrack {
  background-color: %19;
  border-bottom: 1px solid %21;
}
#ModernTimelineScrollArea {
  background-color: %19;
  border: none;
}
#ModernTimelineScrollArea > QWidget > QWidget {
  background-color: %19;
}
#ModernTimelineScrollBar {
  background-color: %20;
  min-height: 14px;
  max-height: 14px;
}
#ModernTimelineAudioWave {
  color: %17;
}
#ModernTimelineKeyframe {
  background-color: %18;
}
#ModernTimelinePlayhead {
  background-color: %13;
}
#ModernTimelineSelection {
  background-color: %3;
}
/* Xsheet grid: flat header, hairline grid, accent selection. */
#Xsheet, #XsheetWidget, QTableView#XsheetView {
  background-color: %22;
  alternate-background-color: %19;
  gridline-color: %23;
  selection-background-color: %3;
  selection-color: %2;
}
QHeaderView#XsheetHeader::section {
  background-color: %24;
  color: %2;
  border: none;
  border-right: 1px solid %23;
  border-bottom: 1px solid %23;
  padding: 4px 6px;
}

/* ---------- Room tabs (future) ---------- */
#RoomTabBar::tab {
  background-color: %7;
  color: %16;
  padding: 8px 18px;
  border: none;
  margin-right: 1px;
}
#RoomTabBar::tab:selected {
  background-color: %5;
  color: %2;
  border-bottom: 2px solid %13;
}
  )")
      .arg(c.bgBase.name())                   // %1
      .arg(c.textPrimary.name())              // %2
      .arg(c.selected.name(QColor::HexArgb))  // %3
      .arg(c.bgDeep.name())                   // %4
      .arg(c.surface.name())                  // %5
      .arg(c.border.name())                   // %6
      .arg(c.bgElevated.name())               // %7
      .arg(r.smallRadius)                     // %8
      .arg(c.bgHover.name())                  // %9
      .arg(c.bgActive.name())                 // %10
      .arg(c.borderStrong.name())             // %11
      .arg(c.textDisabled.name())             // %12
      .arg(c.accent.name())                   // %13
      .arg(c.textInverse.name())              // %14
      .arg(c.accentHover.name())              // %15
      .arg(c.textSecondary.name())            // %16
      .arg(c.audioWave.name())                // %17
      .arg(c.keyframe.name())                 // %18
      .arg(c.timelineBg.name())               // %19
      .arg(c.timelineHeaderBg.name())         // %20
      .arg(c.timelineGrid.name())             // %21
      .arg(c.xsheetBg.name())                 // %22
      .arg(c.xsheetGrid.name())               // %23
      .arg(c.xsheetHeaderBg.name());          // %24
}

}  // namespace OTTheme
