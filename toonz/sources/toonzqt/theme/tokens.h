#pragma once

/**
 * OpenToonz Next – Design tokens
 *
 * Central place for color, spacing and radius values used by the modern UI.
 * These values should be the single source of truth for ThemeManager and QSS generation.
 */

#include <QColor>
#include <QString>

namespace OTTheme {

enum class ThemeId {
  Dark,
  Light,
  HighContrast
};

struct ColorTokens {
  // Backgrounds
  QColor bgDeep;
  QColor bgBase;
  QColor bgElevated;
  QColor bgHover;
  QColor bgActive;

  // Surfaces
  QColor surface;
  QColor surface2;

  // Borders
  QColor border;
  QColor borderStrong;

  // Text
  QColor textPrimary;
  QColor textSecondary;
  QColor textDisabled;
  QColor textInverse;

  // Accent
  QColor accent;
  QColor accentHover;
  QColor accentMuted;

  // Semantic
  QColor success;
  QColor warning;
  QColor error;
  QColor info;

  // Timeline / Audio
  QColor audioWave;
  QColor keyframe;
  QColor selected;
};

struct SpacingTokens {
  int xs  = 4;
  int sm  = 8;
  int md  = 12;
  int lg  = 16;
  int xl  = 24;
  int xxl = 32;
};

struct RadiusTokens {
  int smallRadius  = 4;
  int mediumRadius = 8;
  int largeRadius  = 12;
};

ColorTokens darkTokens();
ColorTokens lightTokens();
ColorTokens highContrastTokens();

} // namespace OTTheme
