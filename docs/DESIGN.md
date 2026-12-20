# OpenToonz Next – Design System

## Goals

- Dark-first, professional animation tool look
- Excellent readability for long drawing sessions
- High-DPI native support
- Consistent spacing, radius, elevation and color tokens
- Easy theme switching (Dark / Light / High Contrast)

## Color Tokens (Dark theme – default)

```css
/* Backgrounds */
--ot-bg-deep:          #0f1115;
--ot-bg-base:          #161a21;
--ot-bg-elevated:      #1e2430;
--ot-bg-hover:         #272e3d;
--ot-bg-active:        #323b4f;

/* Surfaces / Panels */
--ot-surface:          #1a1f2b;
--ot-surface-2:        #222836;

/* Borders */
--ot-border:           #2e3648;
--ot-border-strong:    #3d4660;

/* Text */
--ot-text-primary:     #e8ecf4;
--ot-text-secondary:   #a8b0c4;
--ot-text-disabled:    #6b7388;
--ot-text-inverse:     #0f1115;

/* Accent (OpenToonz green heritage + modern) */
--ot-accent:           #3ecf8e;
--ot-accent-hover:     #4ae09d;
--ot-accent-muted:     #2a9d6a;

/* Semantic */
--ot-success:          #3ecf8e;
--ot-warning:          #f0b429;
--ot-error:            #f07178;
--ot-info:             #5c9fd6;

/* Timeline / Audio specific */
--ot-audio-wave:       #5c9fd6;
--ot-keyframe:         #f0b429;
--ot-selected:         #3ecf8e33;
```

## Spacing Scale

```
4px, 8px, 12px, 16px, 20px, 24px, 32px, 40px, 48px, 64px
```

## Radius

- Small controls: 4px
- Cards / panels: 8px
- Dialogs / large surfaces: 12px

## Typography

- Primary UI font: Inter (or system UI font fallback)
- Monospace (for values, code, frame numbers): JetBrains Mono or system mono
- Base size: 13–14 px
- Hierarchy: 11 / 13 / 14 / 16 / 20 / 24

## Elevation / Shadows

- Level 0: none
- Level 1: 0 1px 3px rgba(0,0,0,0.35)
- Level 2: 0 4px 12px rgba(0,0,0,0.4)
- Level 3: 0 12px 32px rgba(0,0,0,0.5)

## Iconography

- Prefer SVG monoline icons, 16×16 and 20×20
- Recolorable via `currentColor`
- Keep classic OpenToonz tool icons but redraw them in the new style

## Component Guidelines

### Panels / Dock widgets
- Header height 32–36 px
- Subtle bottom border
- Title + optional actions on the right

### Timeline
- Layer headers clearly separated
- Waveform color uses `--ot-audio-wave`
- Selection uses translucent accent

### Buttons
- Primary: accent fill
- Secondary: outlined or subtle surface
- Icon buttons: 28–32 px hit area

## Implementation Notes

- All colors must go through a `ThemeManager` (see `toonz/sources/toonzqt/theme/`)
- QSS files should only reference CSS variables or be generated from the token set
- Support runtime theme switch without restart
