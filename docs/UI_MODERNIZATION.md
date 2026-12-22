# UI Modernization Plan (Phase 1) – Updated

## Completed in this iteration

- [x] Design system tokens (`tokens.h`)
- [x] ThemeManager singleton with Dark / Light / HighContrast
- [x] Significantly expanded QSS covering:
  - Main window, docks, menus, toolbars
  - Buttons (normal + primary)
  - Tabs, scrollbars, inputs, sliders
  - Tree/List/Table views
  - Status bar, tooltips
  - Special classes for ModernTimeline
- [x] ModernTimeline stub (`moderntimeline.h/.cpp`)
  - Ruler with frame ticks + playhead
  - Drawing level tracks + Audio tracks (placeholder waveform)
  - Basic click-to-seek
  - Ready to grow into full multi-track editor

## Immediate next steps

1. **ThemeManager integrated (2026-12-22)** ✅
   - `main.cpp` passes the legacy stylesheet via `setBaseStyleSheet()` and
     applies the persisted theme (`QSettings ui/theme`, `OPENTOONZ_THEME`
     override). Modern QSS is appended after legacy, never replaces it.
   - Runtime switch: `Ctrl+Shift+T` cycles Dark/Light/HighContrast.
   - Menu entry Customize → Theme → Dark / Light / High Contrast (checkable,
     exclusive QActionGroup, synced with themeChanged) added 2026-12-22.

2. **Wire ModernTimeline into a Room**
   - Create a new `TPanel` subclass that hosts `OTModern::ModernTimeline`
   - Add it to the Drawing or a new “Timeline” room
   - Keep classic Xsheet available side-by-side during transition

3. **Docking upgrade**
   - Evaluate Qt Advanced Docking System vs current custom DockLayout
   - Create thin adapter layer so existing `TPanel` continues to work

4. **Expand ModernTimeline**
   - Real data binding to TXsheet / levels
   - Zoom (Ctrl+Wheel), horizontal scroll, scrubbing
   - Audio waveform from real sound columns
   - Volume automation lanes
   - Multi-selection, drag reorder of tracks

## Directory layout (current)

```
toonz/sources/toonzqt/
├── theme/
│   ├── tokens.h
│   ├── thememanager.h
│   └── thememanager.cpp
└── modern_timeline/
    ├── moderntimeline.h
    └── moderntimeline.cpp
```

## Success criteria for Phase 1 (remaining)

- Theme can be switched at runtime (Ctrl+Shift+T today, menu TODO)
- ModernTimeline appears in at least one Room and can seek frames
- Docking feels modern and stable
- Visual consistency across the main panels

## Iteration 2026-12-22 (cells, waveform, float core, Godot)

- ModernTimeline: real TXsheet cells/exposures, selection, horizontal
  scroll synced ruler/tracks, real audio waveform peaks from
  `TXshSoundColumn` (honest "no audio data" state, demo/fake data removed).
- Floating-point core foundation: `tfloatraster.h/.cpp` (`TFloat`
  conversions/ops/selfCheck in tnzcore); OCIO not integrated.
- Godot plugin initial phase in `plugins/godot/` (GDScript player for
  xsheet JSON schema v1, canvas stub, separate GDExtension skeleton).
- Pre-main Q&A gate added to `docs/QA.md`: current verdict NO-GO for
  main/master until CI/build evidence exists. Work stays on `ui-modern`.
