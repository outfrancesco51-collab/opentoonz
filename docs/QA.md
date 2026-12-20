# OpenToonz Next — Q&A avanzato

## Architettura

**D: Il ThemeManager nuovo sostituisce quello storico in `gutil.h`?**
No. `ThemeManager` upstream (icone, proprietà custom del foglio di stile) resta. `OTTheme::ThemeManager` è un layer aggiuntivo: token di colore, temi Dark / Light / High Contrast e QSS generato. Viene applicato in `main.cpp` **dopo** `a.setStyleSheet(currentStyle)`, così il look moderno non viene sovrascritto dal foglio di stile legacy.

**D: Perché il tema è forzato a Dark?**
È il default della Fase 1. La preferenza utente e la voce di menu arriveranno quando il ThemeManager sarà collegato a `Preferences`.

**D: ModernTimeline sostituisce Xsheet?**
Non ancora. È uno stub compilato dentro `toonzqt` (ruler, playhead, tracce drawing e audio placeholder). L'Xsheet classico resta il timeline di produzione finché il binding a `TXsheet` non è completo.

**D: I buffer float32 sono già nel renderer?**
No. `docs/CORE_FLOAT.md` descrive `TPixelF` / `TRasterFP` e OCIO. Il codice di rendering è ancora quello upstream.

**D: L'audio DSP è attivo?**
No. L'audio attuale di OpenToonz (WAV/AIFF, waveform in colonna) non è stato rimosso. `docs/AUDIO_TIMELINE.md` e le tracce audio di `ModernTimeline` sono il punto di innesto.

**D: Il plugin Godot è nella build?**
No. `docs/GODOT_PLUGIN.md` fissa il layout (`gdextension/` + addon). Non c'è ancora una GDExtension compilata.

## Build

**D: Cosa devo aggiungere a CMake?**
`toonz/sources/toonzqt/CMakeLists.txt` elenca:
- `theme/thememanager.h` e `modern_timeline/moderntimeline.h` in `MOC_HEADERS` (hanno `Q_OBJECT`)
- `theme/thememanager.cpp` e `modern_timeline/moderntimeline.cpp` in `SOURCES`

**D: Qt 5 o Qt 6?**
Il codice attuale resta su Qt 5, come upstream. Il passaggio a Qt 6 è un obiettivo di roadmap, non di questa release.

**D: Come verifico che il tema parte?**
Compila il branch, avvia OpenToonz: dopo il caricamento del foglio di stile legacy, `OTTheme::ThemeManager::instance().setTheme(Dark)` riapplica il QSS moderno (dock, menu, scrollbar, input, classi `#ModernTimeline*`).

## Git

**D: Qual è il branch di lavoro?**
`ui-modern`, poi merge su `master`.

**D: Il `main.cpp` precedente era troncato. È stato ripristinato?**
Sì. Il file è di nuovo il `main.cpp` upstream completo, con due sole aggiunte: l'include `toonzqt/theme/thememanager.h` e la chiamata `setTheme` dopo `setStyleSheet`.

## Limiti noti

- Il QSS moderno può coprire solo in parte i widget disegnati a mano (`paintEvent`).
- `ModernTimeline` non legge ancora livelli né audio reali (`qrand` è solo un placeholder della waveform).
- Nessun installer in questa release: è un tag di sorgenti.
