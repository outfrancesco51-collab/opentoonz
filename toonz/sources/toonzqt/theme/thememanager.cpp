#include "thememanager.h"

#include <QApplication>
#include <QStyle>

namespace OTTheme {

ColorTokens darkTokens() {
  ColorTokens t;
  t.bgDeep        = QColor("#0f1115");
  t.bgBase        = QColor("#161a21");
  t.bgElevated    = QColor("#1e2430");
  t.bgHover       = QColor("#272e3d");
  t.bgActive      = QColor("#323b4f");

  t.surface       = QColor("#1a1f2b");
  t.surface2      = QColor("#222836");

  t.border        = QColor("#2e3648");
  t.borderStrong  = QColor("#3d4660");

  t.textPrimary   = QColor("#e8ecf4");
  t.textSecondary = QColor("#a8b0c4");
  t.textDisabled  = QColor("#6b7388");
  t.textInverse   = QColor("#0f1115");

  t.accent        = QColor("#3ecf8e");
  t.accentHover   = QColor("#4ae09d");
  t.accentMuted   = QColor("#2a9d6a");

  t.success       = QColor("#3ecf8e");
  t.warning       = QColor("#f0b429");
  t.error         = QColor("#f07178");
  t.info          = QColor("#5c9fd6");

  t.audioWave     = QColor("#5c9fd6");
  t.keyframe      = QColor("#f0b429");
  t.selected      = QColor(62, 207, 142, 51); // accent with alpha
  return t;
}

ColorTokens lightTokens() {
  ColorTokens t;
  t.bgDeep        = QColor("#f4f5f7");
  t.bgBase        = QColor("#ffffff");
  t.bgElevated    = QColor("#ffffff");
  t.bgHover       = QColor("#eef0f4");
  t.bgActive      = QColor("#e2e6ee");

  t.surface       = QColor("#ffffff");
  t.surface2      = QColor("#f7f8fa");

  t.border        = QColor("#d0d5e0");
  t.borderStrong  = QColor("#b0b8cc");

  t.textPrimary   = QColor("#1a1f2b");
  t.textSecondary = QColor("#5a6478");
  t.textDisabled  = QColor("#9aa3b5");
  t.textInverse   = QColor("#ffffff");

  t.accent        = QColor("#2a9d6a");
  t.accentHover   = QColor("#3ecf8e");
  t.accentMuted   = QColor("#1e7a52");

  t.success       = QColor("#2a9d6a");
  t.warning       = QColor("#d4940a");
  t.error         = QColor("#d64550");
  t.info          = QColor("#3a7bbf");

  t.audioWave     = QColor("#3a7bbf");
  t.keyframe      = QColor("#d4940a");
  t.selected      = QColor(42, 157, 106, 40);
  return t;
}

ColorTokens highContrastTokens() {
  // Start from dark and push contrast further
  ColorTokens t = darkTokens();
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

void ThemeManager::setTheme(ThemeId id) {
  if (id == m_currentTheme)
    return;
  m_currentTheme = id;
  loadTokens(id);
  applyToApplication();
  emit themeChanged(id);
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
  if (!qApp)
    return;
  qApp->setStyleSheet(generateStyleSheet());
}

QString ThemeManager::generateStyleSheet() const {
  // Minimal starter QSS – will be expanded significantly
  const auto &c = m_colors;
  return QString(R"(
    QWidget {
      background-color: %1;
      color: %2;
      font-size: 13px;
    }
    QMainWindow, QDialog {
      background-color: %3;
    }
    QDockWidget, QFrame[frameShape="4"] {
      background-color: %4;
      border: 1px solid %5;
    }
    QMenuBar, QToolBar {
      background-color: %4;
      border-bottom: 1px solid %5;
    }
    QPushButton {
      background-color: %6;
      color: %7;
      border: 1px solid %5;
      border-radius: 4px;
      padding: 4px 12px;
    }
    QPushButton:hover {
      background-color: %8;
    }
    QPushButton:pressed {
      background-color: %9;
    }
  )")
  .arg(c.bgBase.name())
  .arg(c.textPrimary.name())
  .arg(c.bgDeep.name())
  .arg(c.surface.name())
  .arg(c.border.name())
  .arg(c.bgElevated.name())
  .arg(c.textPrimary.name())
  .arg(c.bgHover.name())
  .arg(c.bgActive.name());
}

} // namespace OTTheme
