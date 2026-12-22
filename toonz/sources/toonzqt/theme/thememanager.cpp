#include "thememanager.h"

#include <QApplication>
#include <QSettings>
#include <QStyle>

namespace OTTheme {

ColorTokens darkTokens() {
  ColorTokens t;
  t.bgDeep     = QColor("#0f1115");
  t.bgBase     = QColor("#161a21");
  t.bgElevated = QColor("#1e2430");
  t.bgHover    = QColor("#272e3d");
  t.bgActive   = QColor("#323b4f");

  t.surface  = QColor("#1a1f2b");
  t.surface2 = QColor("#222836");

  t.border       = QColor("#2e3648");
  t.borderStrong = QColor("#3d4660");

  t.textPrimary   = QColor("#e8ecf4");
  t.textSecondary = QColor("#a8b0c4");
  t.textDisabled  = QColor("#6b7388");
  t.textInverse   = QColor("#0f1115");

  t.accent      = QColor("#3ecf8e");
  t.accentHover = QColor("#4ae09d");
  t.accentMuted = QColor("#2a9d6a");

  t.success = QColor("#3ecf8e");
  t.warning = QColor("#f0b429");
  t.error   = QColor("#f07178");
  t.info    = QColor("#5c9fd6");

  t.audioWave = QColor("#5c9fd6");
  t.keyframe  = QColor("#f0b429");
  t.selected  = QColor(62, 207, 142, 51);
  return t;
}

ColorTokens lightTokens() {
  ColorTokens t;
  t.bgDeep     = QColor("#f4f5f7");
  t.bgBase     = QColor("#ffffff");
  t.bgElevated = QColor("#ffffff");
  t.bgHover    = QColor("#eef0f4");
  t.bgActive   = QColor("#e2e6ee");

  t.surface  = QColor("#ffffff");
  t.surface2 = QColor("#f7f8fa");

  t.border       = QColor("#d0d5e0");
  t.borderStrong = QColor("#b0b8cc");

  t.textPrimary   = QColor("#1a1f2b");
  t.textSecondary = QColor("#5a6478");
  t.textDisabled  = QColor("#9aa3b5");
  t.textInverse   = QColor("#ffffff");

  t.accent      = QColor("#2a9d6a");
  t.accentHover = QColor("#3ecf8e");
  t.accentMuted = QColor("#1e7a52");

  t.success = QColor("#2a9d6a");
  t.warning = QColor("#d4940a");
  t.error   = QColor("#d64550");
  t.info    = QColor("#3a7bbf");

  t.audioWave = QColor("#3a7bbf");
  t.keyframe  = QColor("#d4940a");
  t.selected  = QColor(42, 157, 106, 40);
  return t;
}

ColorTokens highContrastTokens() {
  ColorTokens t   = darkTokens();
  t.textPrimary   = QColor("#ffffff");
  t.textSecondary = QColor("#d0d5e0");
  t.border        = QColor("#6b7388");
  t.accent        = QColor("#5dffb0");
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
  padding: 6px 10px;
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
  padding: 7px 16px;
  margin-right: 2px;
  border-top-left-radius: 6px;
  border-top-right-radius: 6px;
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
  width: 10px;
  margin: 0;
}
QScrollBar::handle:vertical {
  background: %11;
  border-radius: 5px;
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
  height: 10px;
}
QScrollBar::handle:horizontal {
  background: %11;
  border-radius: 5px;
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

/* ---------- Timeline specific classes (ModernTimeline) ---------- */
#ModernTimeline {
  background-color: %4;
}
#ModernTimelineHeader {
  background-color: %5;
  border-bottom: 1px solid %6;
}
#ModernTimelineTrack {
  background-color: %5;
  border-bottom: 1px solid %6;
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
      .arg(c.keyframe.name());                // %18
}

}  // namespace OTTheme
