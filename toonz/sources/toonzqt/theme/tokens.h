#pragma once

/**
 * OpenToonz Next – Design tokens
 *
 * Central place for color, spacing and radius values used by the modern UI.
 * These values should be the single source of truth for ThemeManager and QSS
 * generation.
 */

#include <QColor>
#include <QString>

namespace OTTheme {

enum class ThemeId { Dark, Light, HighContrast };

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

  // Timeline / Xsheet (Tahoma2D-inspired: flat surfaces, one accent).
  // Kept separate from the generic surfaces so the grid, cells and
  // playhead stay readable in both the light and the dark theme.
  QColor timelineBg;         // track area background
  QColor timelineTrackAlt;   // alternating track row
  QColor timelineHeaderBg;   // ruler + track label column
  QColor timelineGrid;       // minor frame grid lines
  QColor timelineGridMajor;  // major frame grid lines
  QColor timelineCell;       // exposure cell fill
  QColor timelineCellBorder;
  QColor timelineCellText;
  QColor playhead;           // == accent, named for the paint code
  QColor xsheetBg;           // xsheet grid background
  QColor xsheetHeaderBg;     // xsheet column/row headers
  QColor xsheetGrid;         // xsheet cell grid lines
};

struct SpacingTokens {
  int xs  = 4;
  int sm  = 8;
  int md  = 12;
  int lg  = 16;
  int xl  = 24;
  int xxl = 32;
};

// Flat Tahoma2D-like surfaces: barely-there rounding, no pill shapes.
struct RadiusTokens {
  int smallRadius  = 3;
  int mediumRadius = 4;
  int largeRadius  = 6;
};

ColorTokens darkTokens();
ColorTokens lightTokens();
ColorTokens highContrastTokens();

}  // namespace OTTheme
