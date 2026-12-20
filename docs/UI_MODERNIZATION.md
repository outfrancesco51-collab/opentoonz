# UI Modernization Plan (Phase 1)

## Immediate Tasks

1. **Design System foundation**
   - Color tokens (see DESIGN.md)
   - ThemeManager class
   - Base QSS that uses the tokens

2. **Docking**
   - Evaluate and integrate Qt Advanced Docking System
   - Create adapter so existing `TPanel` continues to work
   - Support auto-hide, tabbed docking, multi-monitor floating

3. **MainWindow / Rooms**
   - Cleaner room tabs
   - Better default layouts for Drawing, Cleanup, Paint, Compose, Audio
   - Persist modern layouts

4. **Timeline**
   - Improve horizontal Timeline view
   - Prepare visual design for audio tracks (waveforms, volume, mute/solo)
   - Better layer headers and selection feedback

5. **Icons & Polish**
   - New SVG icon set
   - Consistent spacing and radii everywhere
   - High-DPI fixes

## Suggested Directory Structure (new files)

```
toonz/sources/toonzqt/
├── theme/
│   ├── thememanager.h
│   ├── thememanager.cpp
│   ├── tokens.h
│   └── themes/
│       ├── dark.qss
│       └── light.qss
├── docking/               # ADS wrapper / adapters
└── modern_timeline/       # New timeline widgets (later)
```

## First Code Deliverables (next commits)

- `ThemeManager` skeleton
- Dark theme QSS that can already be applied
- Updated README section describing the fork goals

## Success Criteria for Phase 1

- Application starts with a modern dark look
- Users can switch themes at runtime
- Docking feels professional and stable
- Timeline is ready to host advanced audio tracks
