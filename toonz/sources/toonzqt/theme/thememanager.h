#pragma once

#include "tokens.h"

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

class ThemeManager : public QObject {
  Q_OBJECT

public:
  static ThemeManager &instance();

  ThemeId currentTheme() const { return m_currentTheme; }
  const ColorTokens &colors() const { return m_colors; }
  const SpacingTokens &spacing() const { return m_spacing; }
  const RadiusTokens &radius() const { return m_radius; }

  void setTheme(ThemeId id);
  void applyToApplication();

signals:
  void themeChanged(ThemeId newTheme);

private:
  explicit ThemeManager(QObject *parent = nullptr);
  ThemeManager(const ThemeManager &) = delete;
  ThemeManager &operator=(const ThemeManager &) = delete;

  void loadTokens(ThemeId id);
  QString generateStyleSheet() const;

  ThemeId m_currentTheme = ThemeId::Dark;
  ColorTokens m_colors;
  SpacingTokens m_spacing;
  RadiusTokens m_radius;
};

} // namespace OTTheme
