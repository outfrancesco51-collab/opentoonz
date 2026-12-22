# OpenToonz Next — Q&A avanzato

Branch di lavoro: `ui-modern`. Base upstream: `c09fc448`.
Stato verificato staticamente il 2026-12-22 (nessuna build locale eseguita in
questa sessione: vedi "Build e CI").

## Tema e ThemeManager

**D: Perché prima il tema moderno non si vedeva all'avvio?**
Bug reale trovato in audit: `ThemeManager` nasce con `m_currentTheme = Dark` e
`setTheme()` ritornava subito se l'id era uguale al corrente. `main.cpp`
chiamava `setTheme(Dark)`, quindi `applyToApplication()` non veniva mai
eseguita e il QSS moderno non veniva mai installato. Fix: `setTheme()` applica
sempre; `themeChanged` viene emesso solo se il tema cambia davvero.

**D: Il QSS moderno sostituisce il foglio di stile legacy?**
No, e non deve. Il legacy contiene proprietà custom lette da
`ThemeManager::parseCustomPropertiesFromStylesheet()` (icone, colori
interfaccia) e regole per widget storici. Ora `main.cpp` passa il legacy a
`setBaseStyleSheet(currentStyle)` e `applyToApplication()` installa
`legacy + "\n" + QSS moderno`: a parità di specificità vince l'ultima regola,
quindi il moderno sovrascrive solo ciò che dichiara.

**D: Come cambio tema? È persistente?**
- `Ctrl+Shift+T` in finestra principale: Dark → Light → HighContrast → Dark.
- La scelta è salvata in `QSettings("OpenToonzNext","OpenToonz")`, chiave
  `ui/theme` (`dark|light|high-contrast`), e ricaricata all'avvio con
  `ThemeManager::persistedTheme()`.
- Override per QA/screenshot: variabile d'ambiente
  `OPENTOONZ_THEME=dark|light|high-contrast` (vince su QSettings, non lo
  sovrascrive finché non cambi tema a runtime).
- Manca ancora la voce di menu View → Theme: va aggiunta in
  `menubarcommand`/`CommandManager` con tre action checkable che chiamano
  `setTheme()`; la scorciatoia è il ponte finché quel lavoro non è fatto.

**D: Perché QSettings e non `Preferences` upstream?**
`Preferences` è il sistema storico (file `.ini` del profilo, molte chiavi
tipizzate). Aggiungere una chiave lì è la destinazione giusta a regime, ma
tocca header condivisi e il pannello preferenze. QSettings isola la Fase 1:
zero rischio per upstream, migrazione futura = leggere `ui/theme` una volta e
scriverlo nella nuova chiave Preferences.

**D: I due `ThemeManager` si confondono?**
Sono classi diverse: `::ThemeManager` (in `toonzqt/gutil.h`, icone e proprietà
custom, singleton `getInstance()`) e `OTTheme::ThemeManager` (token + QSS,
singleton `instance()`). In `main.cpp` coesistono entrambe; il namespace
`OTTheme::` è obbligatorio per la nuova. Rinominare la nuova in
`OTTheme::ModernTheme` è possibile ma churn: rimandato.

**D: Perché `DVAPI` su `OTTheme::ThemeManager` e `OTModern::ModernTimeline`?**
`toonzqt` è una libreria condivisa. Senza `DV_EXPORT_API` (macro in
`tcommon.h`, attiva con `TOONZQT_EXPORTS`) i simboli non vengono esportati su
Windows e l'eseguibile `toonz` che chiama `instance()/setTheme()` fallisce al
link con unresolved external. Prima nessuno li chiamava da fuori `toonzqt`
(tranne `main.cpp`, che quindi era già a rischio link su MSVC).

**D: I token sono la fonte unica di verità?**
Quasi: `tokens.h` + `darkTokens()/lightTokens()/highContrastTokens()` in
`thememanager.cpp` alimentano il QSS generato e ora anche i `paintEvent` di
`ModernTimeline` (ruler, playhead, waveform, selezione leggono
`ThemeManager::instance().colors()` e si ridipingono su `themeChanged`).
Restano colori hardcoded nei widget storici disegnati a mano: vanno migrati
pannello per pannello, non con un find/replace cieco.

## ModernTimeline

**D: Sostituisce Xsheet? È collegata ai dati reali?**
No e no. È un widget compilato in `toonzqt`, non ancora istanziato in nessuna
Room/pannello, con tracce demo. Xsheet resta il timeline di produzione.
Collegarla richiede un `TPanel` host + binding a `TXsheet` (colonne, livelli,
audio, frame corrente di `TApp`): è il prossimo passo strutturale, da fare
leggendo il sistema pannelli upstream, non alla cieca.

**D: Cosa fa davvero oggi?**
Ruler con tick e numeri, playhead, click/drag sul ruler per seek
(`currentFrameChanged`), tracce drawing (blocchi cella) e audio (waveform
placeholder deterministica), `Ctrl+Rotella` per zoom 0.25–64 px/frame
(`zoomChanged`), colori da token con repaint al cambio tema.

**D: Perché la waveform non usa più `qrand()`?**
`qrand()` a ogni `paintEvent` ridisegnava una waveform diversa a ogni repaint
(sfarfallio) ed è deprecato in Qt 5.15+. Ora è una somma di seni deterministica:
stessa forma a ogni repaint, zero stato. Resta un placeholder finché non
arrivano i campioni veri dalle colonne audio.

**D: La colonna etichette da 120px è coerente tra ruler e tracce?**
Prima no: le tracce partivano a x=120, il ruler a x=0, e il click-seek non
sottraeva l'offset. Ora `ModernTimeline::kHeaderWidth = 120` è condivisa da
ruler, tracce e mapping mouse→frame.

## Docking e Rooms

**D: Qt Advanced Docking System / KDDockWidgets sono integrati?**
No. Upstream usa il suo `DockLayout` + Rooms. Sostituirlo è la parte più
rischiosa della Fase 1 (layout salvati, pannelli flottanti, geometria
`mainwindow.ini`). Ordine consigliato: prima tema+timeline stabili, poi
adapter sottile che espone i `TPanel` esistenti al nuovo docking, con fallback
al layout classico dietro flag.

## Build e CI

**D: Cosa elenca CMake?**
`toonz/sources/toonzqt/CMakeLists.txt`: `theme/thememanager.h` e
`modern_timeline/moderntimeline.h` in `MOC_HEADERS` (hanno `Q_OBJECT`, serve
`qt5_wrap_cpp`), i due `.cpp` in `SOURCES`. `tokens.h` non ha `Q_OBJECT` e non
va in MOC.

**D: La CI copre il branch `ui-modern`?**
No. `.github/workflows/workflow_windows.yml` gira su push a `master` e su PR.
Push su `ui-modern` senza PR = nessuna CI. Per avere il segnale: aprire una PR
`ui-modern → master` (anche draft) oppure aggiungere `ui-modern` ai branch del
workflow (modifica workflow = commit manuale di Francy, il connettore Muse non
può pushare `.github/workflows/`).

**D: Qt 5 o Qt 6?**
Qt 5.15.2 custom (WinTab) come upstream. Il codice nuovo usa solo API Qt5
(`QShortcut`, `QSettings`, `qEnvironmentVariable`, `Qt::ControlModifier`).
Qt 6 è roadmap, non questa fase: `QWheelEvent::angleDelta()` e i signal/slot
usati sono già compatibili.

**D: Cosa è stato verificato in questa sessione?**
Lettura statica completa del diff `c09fc448..806adb52` (16 file), controllo
include/namespace/MOC/CMake, coerenza offset/zoom/token, sintassi dei file
modificati. **Non** è stata eseguita una build locale (toolchain Qt5/MSVC non
disponibile qui) e la CI non è stata vista verde: la prova è la prima run su
PR o il build locale di Francy.

## Rischi e limiti noti

- Il QSS globale `QWidget { background-color: ... }` è aggressivo: può
  appiattire widget che si aspettano sfondo trasparente (canvas, viewer).
  Se emergono regressioni visive, restringere i selettori a classi/pannelli.
- `font-size: 13px` nel QSS può confliggere con la preferenza dimensione font
  interfaccia upstream.
- HighContrast oggi è Dark con testo/bordi/accento rafforzati, non un tema
  accessibilità completo (mancano focus ring dedicati e contrasto verificato
  WCAG sulle coppie token).
- ModernTimeline: niente scroll orizzontale, selezione, drag tracce, celle o
  waveform reali. Binding attuale: colonne/tracce, frame count, playhead e
  seek bidirezionale con `TXsheet`/`TFrameHandle`.
- Float32/OCIO, audio DSP e plugin Godot sono documenti di roadmap
  (`docs/CORE_FLOAT.md`, `docs/AUDIO_TIMELINE.md`, `docs/GODOT_PLUGIN.md`),
  non codice attivo.

## Prossimi step (in ordine)

1. PR draft `ui-modern → master` per accendere la CI Windows e leggere i log.
2. Celle reali in ModernTimeline (livelli/cell column), waveform audio vera,
   scroll orizzontale e selezione.
3. Valutazione docking (ADS vs KDDockWidgets) con adapter e flag di fallback.

## Menu Theme + Room Timeline (2026-12-22)

**D: Dove si cambia tema dal menu?**
Customize → Theme → Dark / Light / High Contrast, in tutte le Room menubar
(Cleanup, PltEdit, Ink&Paint, Xsheet, Full). Le azioni sono `CommandManager`
(`MI_ThemeDark/Light/HighContrast`, tipo `MenuViewCommandType`), checkable ed
esclusive (`QActionGroup`); la selezione chiama `ThemeManager::setTheme()`
(persistenza `QSettings ui/theme`) e `themeChanged` risincronizza la spunta
quando il tema cambia con Ctrl+Shift+T.

**D: Dove vive ModernTimeline?**
`ModernTimelinePanel` (`toonz/sources/toonz/moderntimelinepanel.*`), registrata
in `TPanelFactory` come `"ModernTimeline"`, dockata sotto la Xsheet nella
Xsheet Room e apribile da Windows → Modern Timeline
(`MI_OpenModernTimeline` + `OpenFloatingPanel`, pattern upstream).

**D: Cosa è collegato davvero a TXsheet?**
Adapter in `syncFromXsheet()`: `getFrameCount()`, una traccia per colonna
(`getColumnCount()/getColumn(i)`, tipo da `TXshColumn::ColumnType`: level →
DrawingLevel, sound/sound-text → Audio, zerary-fx → FX), playhead da
`TFrameHandle::frameSwitched`, seek dal click sulla timeline verso
`TFrameHandle::setFrame()`, refresh su `xsheetSwitched/xsheetChanged`.
Guard `m_syncing` contro il feedback playhead↔seek. Non ancora: nomi colonna
reali (oggi "Column N"/"Audio N"), celle, waveform, selezione, scroll.
