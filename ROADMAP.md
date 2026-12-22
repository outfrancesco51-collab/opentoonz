# OpenToonz Next – Roadmap

This fork aims to modernize OpenToonz into a next-generation 2D animation platform while preserving its Ghibli heritage and professional workflow.

## Vision

- **Modern UI** first (clean, dark-first, high-DPI, powerful docking)
- **Core rewritten** around floating-point buffers + OpenColorIO
- **Extreme cel / 35mm** FX & shaders + professional node-based compositing
- **Audio as first-class citizen** in the timeline (full editing + DSP)
- **Godot integration** via GDExtension so OpenToonz can be used inside Godot for game animation

## Phases

### Phase 1 – UI Modern (current focus – branch `ui-modern`)
- Design system (tokens, dark/light themes, icons)
- Qt Advanced Docking System (or KDDockWidgets) integration
- Modern Timeline / Xsheet views
- Cleaner Rooms / Workspaces
- High-DPI and accessibility improvements
- ThemeManager + QSS infrastructure

### Phase 2 – Core Float + FX & Shaders
- `TPixelF` / `TRasterFP` (float32 / half)
- Full linear workflow + OCIO
- Convert existing FX to float
- New cinematic / cel nodes and shader library

### Phase 3 – Audio Timeline
- Multi-track audio with waveforms
- Non-destructive editing, automation, fades
- Built-in DSP (EQ, compressor, reverb, time-stretch…)
- Frame-accurate sync and lip-sync helpers

### Phase 4 – Godot Plugin
- High-quality exporter / importer
- GDExtension exposing core rendering, brush and timeline subset
- `OpenToonzCanvas` / `OpenToonzPlayer` nodes + EditorPlugin

## Current Status

- [x] Branch `ui-modern` created
- [x] Design system and architecture docs started
- [x] ThemeManager implementation (Dark/Light/HighContrast, QSS appended after
      legacy stylesheet, persisted in QSettings `ui/theme`, Ctrl+Shift+T cycle,
      `OPENTOONZ_THEME` override) — 2026-12-22
- [x] ModernTimeline widget compiled in toonzqt (ruler, playhead, seek,
      Ctrl+Wheel zoom, token colors); not yet hosted in a Room / bound to TXsheet
- [x] Customize → Theme menu (Dark/Light/High Contrast, checkable, synced)
- [x] ModernTimeline TPanel host in Xsheet Room + TXsheet binding
      (columns/tracks, frame count, bidirectional playhead/seek)
- [x] ModernTimeline real cells/exposures + selection + horizontal scroll
- [x] Real audio waveform peaks from TXshSoundColumn (cached, honest empty state)
- [x] Floating-point core foundation (`TFloat` conversions/ops/selfCheck;
      OCIO not integrated, no consumers yet)
- [x] Godot plugin initial phase (`plugins/godot/`: GDScript player for
      xsheet JSON v1, canvas stub, GDExtension skeleton not in main build)
- [x] Godot GDExtension real plugin 2026-12-22: native `OpenToonzPlayer`
      (Node2D) + `OpenToonzXsheet` (Resource) + `OpenToonzCanvas`,
      native JSON schema v1 parser (unit-tested), play/pause/seek/loop,
      signals, inspector properties, texture/placeholder cell drawing,
      CMake + SConstruct (godot-cpp 4.2), example scene; GDScript
      fallback kept as *Script classes. Not yet: level rendering,
      prebuilt binaries in repo, Godot editor smoke test
- [x] Godot editor rooms 2026-12-22: Toonz-XSheet bottom panel (grid,
      playhead, 1's/2's/3's/4's re-timing, insert/delete frame, onion
      skin), Toonz FX main-screen tab (GraphEdit schematic, cel 35mm +
      digital presets, apply-to-scene ShaderMaterial), Palette dock
      (JSON/.gpl), Cleanup and Ink & Paint docks with preview shaders
      (onion_skin, cel_film_35mm, cel_digital_fx, cleanup,
      inkpaint_fill); GDScript classes ToonzXSheetDocument /
      ToonzPalette / ToonzFxGraph / ToonzOnionSkin. Verified with Godot
      4.2.2 headless (plugin/docks load, shaders compile, logic tests).
      Not yet: .pli/.tlv rendering or painting in Godot, .tnz FX
      execution, prebuilt native binaries
- [x] Pre-main Q&A gate in `docs/QA.md` (verdict: NO-GO for main/master
      until CI/build evidence; work stays on `ui-modern`)
- [ ] ADS / docking integration
- [ ] First modern Room layouts
- [x] Draft PR #2 ui-modern -> master opened, Actions enabled, CI triggered
      2026-12-22 (head a4c2f70): Windows/Linux/clang-format red, macOS runner
      failure — see docs/RELEASE_1.0.md for run links and gate status
- [x] PR #2 merged to master 2026-12-22 (5ae7873) after Windows/Linux/
      clang-format CI green; macOS runner capacity failure only
- [x] Release Windows run 51122468392 produced installer artifact
      OpenToonzNext-Setup-1.0.0 (52.6 MB) — but the installed app did not
      open: installer put portable stuff under Program Files (read-only)
      and deleted vc_redist. Fixed in packaging/windows/OpenToonzNext.iss
      (per-user install, vc_redist kept + run, WorkingDir) with
      verify-package.ps1 smoke launch; corrected workflow must be
      committed manually, then re-run Release Windows
- [x] Godot exporter: tools/godot_export.py converts .tnz xsheet timing
      to Godot JSON schema v1 (tests/test_godot_export.py)
- [x] Float core consumer: `Opentoonz --self-check-float` runs
      TFloat::selfCheck headlessly (CI smoke), `--version` prints version
- [ ] OpenToonz Next 1.0.0 release tag v1.0.0-next with fixed installer
      verified opening on a real Windows machine
- [ ] ADS / docking integration, OCIO, audio DSP, GDExtension level rendering

## How to Contribute

1. Work on feature branches off `ui-modern` (or later phase branches).
2. Keep commits focused and well described.
3. Update this ROADMAP when a milestone is reached.

See also:
- `docs/DESIGN.md` – Visual design system
- `docs/ARCHITECTURE.md` – High-level technical architecture
