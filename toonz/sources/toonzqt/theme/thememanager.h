#pragma once

#include "tokens.h"
#include "tcommon.h"

#undef DVAPI
#ifdef TOONZQT_EXPORTS
#define DVAPI DV_EXPORT_API
#else
#define DVAPI DV_IMPORT_API
#endif

#include <QObject>
#include <QString>

/**
 * ThemeManager – central theme and stylesheet controller for OpenToonz Next.
 *
 * Responsibilities:
 *  - Hold the current theme (Dark / Light / HighContrast)
 *  - Provide color / spacing tokens to C++ code
 *  - Apply the corresponding QSS to the application
 *  - Notify the UI when the theme changes
 *
 * Usage (future):
 *   OTTheme::ThemeManager::instance().setTheme(OTTheme::ThemeId::Dark);
 */
namespace OTTheme {

class DVAPI ThemeManager : public QObject {
  Q_OBJECT

public:
  static ThemeManager &instance();

  ThemeId currentTheme() const { return m_currentTheme; }
  const ColorTokens &colors() const { return m_colors; }
  const SpacingTokens &spacing() const { return m_spacing; }
  const RadiusTokens &radius() const { return m_radius; }

  // Applies even when id == currentTheme(): the first call at startup must
  // install the QSS (Dark is the constructor default).
  void setTheme(ThemeId id);
  void cycleTheme();  // Dark -> Light -> HighContrast -> Dark (persisted)
  void applyToApplication();

  // Legacy stylesheet kept underneath: modern QSS is appended, never
  // replaces it, so upstream custom properties/widgets keep working.
  void setBaseStyleSheet(const QString &qss) { m_baseStyleSheet = qss; }
  QString baseStyleSheet() const { return m_baseStyleSheet; }

  static ThemeId persistedTheme();  // QSettings ui/theme, env override
  static QString themeName(ThemeId id);
  static ThemeId themeFromName(const QString &name, ThemeId fallback);

signals:
  void themeChanged(ThemeId newTheme);

private:
  explicit ThemeManager(QObject *parent = nullptr);
  ThemeManager(const ThemeManager &)            = delete;
  ThemeManager &operator=(const ThemeManager &) = delete;

  void loadTokens(ThemeId id);
  QString generateStyleSheet() const;

  ThemeId m_currentTheme = ThemeId::Dark;
  QString m_baseStyleSheet;
  ColorTokens m_colors;
  SpacingTokens m_spacing;
  RadiusTokens m_radius;
};

}  // namespace OTTheme
