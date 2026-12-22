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

## Celle + Waveform + Core float + Godot (2026-12-22)

**D: Le celle in ModernTimeline sono reali?**
Sì. Il pannello legge `TXsheet::getCell(row,col)` per ogni colonna/frame,
raggruppa esposizioni consecutive con `TXshCell::operator==` (stesso livello +
stesso frameId) e disegna blocchi con label = nome livello
(`TXshLevel::getName()`). Click su traccia = selezione + seek, drag = scrub,
scroll orizzontale sincronizzato ruler/tracce (scrollbar, Shift+wheel, zoom
Ctrl+wheel ancorato al cursore). Limite: label senza numero frame (API
`TFrameId` non ancora usata), niente scroll verticale, selezione per indice.

**D: La waveform è vera o placeholder?**
Vera quando c'è audio: `TXshSoundColumn::getOverallSoundTrack()` →
`TSoundTrack::getMinMaxPressure()` per frame (campioni mappati
proporzionalmente, canali L/R fusi, cache per colonna+sampleCount+frameCount).
Senza dati audio il widget mostra linea tratteggiata + "no audio data": la
vecchia sinusoide placeholder e le tracce demo sono state rimosse. Limiti:
canali oltre L/R ignorati; edit audio a parità di sampleCount può servire
peaks in cache; `getOverallSoundTrack()` gira a ogni sync.

**D: Il floating-point core cosa fa davvero?**
`TPixelF`/`TRasterFP` esistevano già upstream. Nuovo modulo
`tfloatraster.h/.cpp` (tnzcore, namespace `TFloat`): conversioni
8/16-bit ↔ float con clamp+round (NaN→0), conversioni raster con wrap
rispettato, add/mul/mix/premultiply/unpremultiply/clamp01/luminance,
`selfCheck()` con roundtrip. **OCIO non è integrato**, nessuna conversione
color-space, renderer/FX/storage non toccati e niente chiama ancora `TFloat`:
è la base compilabile, non la pipeline float. Dettagli in `docs/CORE_FLOAT.md`.

**D: Il plugin Godot cosa fa davvero?**
`plugins/godot/`: addon Godot 4 con `OpenToonzPlayer` GDScript reale che
carica lo schema JSON v1 (fps/frameCount/colonne/celle), play/seek/loop,
segnale `frame_changed`, disegno schematico delle celle attive; sample JSON
valido incluso. `OpenToonzCanvas` è stub dichiarato (`is_stub()=true`).
GDExtension C++ separata (godot-cpp 4.2, non nel CMake principale): classi
native minime, **non parsa ancora JSON** e non linka tnzcore. L'exporter
OpenToonz → JSON non esiste ancora: lo schema v1 è il contratto. Dettagli in
`plugins/godot/README.md` e `docs/GODOT_PLUGIN.md`.

## Q&A gate pre-main (obbligatorio prima di pushare su main/master)

Regola di Francy (2026-12-22): **prima di pushare su main/master, Q&A
avanzato**. Questo gate va riletto e aggiornato a ogni tentativo di merge
`ui-modern → master`. Stato oggi: lavoro solo su `ui-modern`, `master`
intatto.

**D: Build Windows provata?**
No. Nessuna build locale MSVC/Qt5 in questa sessione e nessuna CI vista:
i workflow girano su push a `master` o su PR, e `ui-modern` non ha ancora
una PR. Rischi specifici Windows: export `DVAPI` da `toonzqt`/`tnzcore`
(aggiunti su ThemeManager/ModernTimeline/TFloat), narrowing conversions,
include mancanti (`toonz/txshcell.h`, `tsound.h` assunti per analogia).
Criterio go: PR draft `ui-modern → master` con job Windows verde, o build
locale di Francy senza errori.

**D: Build Linux/macOS provata?**
No, stessa ragione. Rischi: ordine canali pixel (`TNZ_MACHINE_CHANNEL_ORDER_*`
in `TPixelF`), differenze QSettings/QShortcut, GDExtension non testata su
nessuna piattaforma. Criterio go: job Linux/macOS verdi in CI sulla PR.

**D: Regressioni UI legacy?**
Possibili e non misurate: QSS moderno appeso dopo il legacy può appiattire
widget con sfondo trasparente (canvas/viewer), `font-size:13px` può
confliggere con le preferenze, menu Customize→Theme aggiunto a tutte le
Room, pannello ModernTimeline dockato nella Xsheet Room cambia il layout
salvato. Criterio go: avvio reale, giro delle Room, apertura scena esistente,
tema Dark/Light/HighContrast, layout ripristinato dopo riavvio.

**D: Tema: cosa può rompersi?**
Persistenza `QSettings ui/theme` separata da Preferences (migrazione futura),
override `OPENTOONZ_THEME`, HighContrast non verificato WCAG. Rollback tema:
cancellare la chiave QSettings o forzare `OPENTOONZ_THEME=dark`.

**D: Timeline celle/waveform: rischi dati?**
Solo lettura da TXsheet (nessuna scrittura celle), seek via `TFrameHandle`
con guard anti-feedback. Rischi: performance sync su scene lunghe
(`getCell` per frame×colonna + `getOverallSoundTrack()` a ogni
`xsheetChanged`), cache waveform stantia a parità di sampleCount, selezione
per indice dopo riordino colonne. Criterio go: scena reale con livelli+audio,
scrub fluido, waveform coerente con l'audio, nessuna modifica alla scena.

**D: Core float: compatibilità e precisioni?**
Conversioni normalizzate [0,1] con clamp: valori HDR >1 vengono tagliati
nelle conversioni verso 8/16-bit (per design, documentato); roundtrip
8-bit esatto, 16-bit campionato in `selfCheck()`. Nessun cambio a formati
file, renderer o FX: rischio regressione basso finché niente chiama
`TFloat`, ma proprio per questo il valore è solo fondazionale. Criterio go:
`selfCheck()` agganciato a un test/CI e almeno un consumatore reale.

**D: Godot: versioni e API?**
Target Godot 4.2+ (`.gdextension` compatibility 4.2, godot-cpp 4.2).
GDScript non eseguito in Godot in questa sessione; GDExtension compilata
solo contro stub, non contro godot-cpp vero né caricata nell'editor.
Criterio go: addon caricato in Godot 4.x reale, sample JSON riprodotto,
build GDExtension riuscita su almeno una piattaforma.

**D: Rollback se il merge su master va male?**
`ui-modern` è un branch: rollback = non mergiare, o revert del merge commit
su `master`. Nessuna migrazione dati/format: scene e preferenze upstream
restano leggibili (unica chiave nuova: QSettings `ui/theme`, innocua).
Il plugin Godot e `TFloat` sono additivi e rimovibili senza toccare il resto.

**Checklist go/no-go per main/master**
- [ ] PR draft `ui-modern → master` aperta, CI Windows+Linux (+macOS) verde
- [ ] Build locale o CI senza warning nuovi nei file toccati
- [ ] Avvio app + giro Room + scena reale con audio: tema, timeline, waveform ok
- [ ] Nessuna regressione layout/QSS su canvas e viewer
- [ ] `TFloat::selfCheck()` eseguito in CI o da un consumatore
- [ ] Addon Godot caricato in Godot 4.x con sample JSON
- [ ] Questo Q&A aggiornato con gli esiti

**Esito oggi (2026-12-22): NO-GO per main/master.** Motivo: nessuna build e
nessuna CI viste, Godot non eseguito, `selfCheck()` non agganciato. GO per
continuare su `ui-modern` e aprire la PR draft che accende la CI.

## Evidenza CI PR #2 + gate 1.0.0 (2026-12-22)

PR draft #2 `ui-modern -> master`, head `a4c2f70`, Actions abilitato da
Francy e CI accesa con commit trigger.

- Windows Build run 51077335433: **Failure** 6m45s, nessun artifact.
- Linux Build run 51077335421: **Failure** (Ubuntu clang, Fedora; Ubuntu gcc
  cancellato a cascata).
- clang-format run 51077335399: **Failure** 53s.
- MacOS Build run 51077335472: **Failure infrastruttura** (runner macOS
  arm64 non acquisito), non evidenza di errore codice.

Preparazione 1.0.0 in `docs/RELEASE_1.0.md`: note, checklist `.exe`,
workflow release Inno Setup da committare manualmente in
`.github/workflows/workflow_release_windows.yml`. Il workflow Windows
esistente produce solo artifact cartella con `Opentoonz.exe`, non installer
né GitHub Release.

**Esito gate: NO-GO release 1.0.0 definitiva e NO-GO merge master** finché
Windows+Linux+clang-format non sono verdi e l'installer `.exe` non è
generato e smoke-testato.

## Aggiornamento gate: Windows CI verde, GO merge (2026-12-22)

Head `8d3f491` (fix macro Win32 `near` -> `nearlyEqual`, clang-format theme):

- Windows Build PR run 51100404503: **Success** 21m30s, artifact
  `Opentoonz-Windows-...` 73.6 MB.
- Linux Build PR run 51100404701: **Success** 22m22s, artifact clang/gcc.
- clang-format PR run 51100404328: **Success** 27s.
- macOS: runner arm64 non acquisito in precedenza, limite infrastruttura,
  non evidenza di errore codice; da riverificare post-merge.

**Esito gate: GO merge PR #2 su master** su autorizzazione esplicita di
Francy (2026-12-22). Restano aperti, fuori dal gate merge: smoke test app/
installer su Windows reale, Godot caricato in editor, `TFloat::selfCheck()`
agganciato a CI/consumatore, release installer 1.0.0.

## Installer non si apre (2026-12-22, run 51122468392)

Release Windows success, installer artifact 52.6 MB, ma app installata non
si apre. Cause nel packaging, non nella build (Windows CI verde con
artifact): (1) Inno Setup installava in Program Files e l'app portable
scrive profili/cache/sandbox in portablestuff\ accanto all'exe, read-only
per utenti normali; (2) lo step package cancellava vc_redist.x64.exe, quindi
macchine senza runtime VC++ 2015-2022 non avviano l'exe. Fix:
packaging/windows/OpenToonzNext.iss (install per-utente in
%LOCALAPPDATA%\Programs, vc_redist tenuto ed eseguito, WorkingDir {app}) e
packaging/windows/verify-package.ps1 (controllo DLL/Qt/portablestuff +
smoke launch 20s). Il workflow release corretto va committato manualmente
in .github/workflows/workflow_release.yml e ri-lanciato; gate release resta
aperto finché l'installer corretto non si apre su Windows reale.


## Godot GDExtension (2026-12-22)

- Native classes registered: `OpenToonzPlayer` (Node2D),
  `OpenToonzXsheet` (Resource), `OpenToonzCanvas` (placeholder,
  `is_stub()` true). Entry symbol `opentoonz_library_init`,
  compatibility_minimum 4.2, libraries declared for Linux/Windows
  x86_64 debug+release and macOS universal debug+release.
- JSON schema v1 parsing is native (`xsheet_data.cpp`, pure C++);
  standalone test `gdextension/tests/test_xsheet_data.cpp` passes
  against `sample/sample_xsheet.json` (48 frames, 4 columns).
- Cell drawing: texture when the cell carries `texture`/`path` or
  `texture_base_path/<label>.png` exists, else labeled placeholder.
  No OpenToonz level rendering claimed.
- Remaining verification: per-platform library builds in CI
  (workflow prepared for manual commit), loading the addon in a real
  Godot 4.2+ editor, example scene playback.
