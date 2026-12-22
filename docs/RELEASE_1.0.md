# OpenToonz Next 1.0.0 — Release notes & checklist (.exe Windows)

Versione fork: **OpenToonz Next 1.0.0** (tag proposto `v1.0.0-next`).
Branch: `ui-modern`, PR draft #2 verso `master`.
Regola gate (Francy, 2026-12-22): niente merge su `master` e niente release
definitiva finché la CI non è verde o i blocker non sono dichiarati qui e in
`docs/QA.md`.

## Novità 1.0.0

- **Tema moderno collegato**: Dark / Light / High Contrast, persistente
  (`QSettings ui/theme`), menu Customize → Theme in tutte le Room,
  `Ctrl+Shift+T`, override `OPENTOONZ_THEME`, QSS moderno appeso dopo il
  legacy (niente perdita di icone/proprietà upstream).
- **Modern Timeline in Room**: pannello dockato sotto la Xsheet, apribile da
  Windows → Modern Timeline, collegato alla `TXsheet` reale.
- **Celle reali**: esposizioni da `TXsheet::getCell`, label nome livello,
  selezione click, scrub drag, scroll orizzontale sincronizzato, zoom
  `Ctrl+Rotella`.
- **Waveform audio reale**: picchi min/max da `TXshSoundColumn` con cache;
  stato vuoto onesto senza audio (niente placeholder finto).
- **Floating-point core (fondazione)**: `TFloat` conversioni 8/16-bit ↔
  float, operazioni raster, `selfCheck()`. OCIO non integrato, nessun
  consumatore ancora: non è la pipeline float completa.
- **Godot plugin fase 1**: addon Godot 4, player GDScript per xsheet JSON
  v1, canvas stub dichiarato, GDExtension separata. Exporter OpenToonz→JSON
  non ancora presente.

## Pacchetto Windows (.exe)

Il workflow esistente `.github/workflows/workflow_windows.yml` compila con
MSVC v142 + Qt 5.15.2 WinTab e produce un **artifact** con cartella
`Opentoonz/` (`Opentoonz.exe` + DLL Qt/OpenCV + `portablestuff/`), **non** un
installer `.exe` di setup e **non** una GitHub Release.

Per la 1.0 con installer serve il workflow di release preparato a parte
(`workflow_release_windows.yml`, da committare manualmente in
`.github/workflows/` perché il connettore Muse non può pushare workflow):
stessa build Windows, poi Inno Setup → `OpenToonzNext-Setup-1.0.0.exe`,
upload artifact e, su tag `v1.0.0-next*`, GitHub Release con asset allegato.

## Checklist go/no-go 1.0.0

- [ ] CI PR #2: Windows verde (artifact con `Opentoonz.exe` presente)
- [ ] CI PR #2: Linux verde (Ubuntu clang/gcc, Fedora)
- [ ] CI PR #2: clang-format verde
- [ ] CI macOS: verde o blocker infrastruttura dichiarato (runner)
- [ ] Workflow release committato da Francy in `.github/workflows/`
- [ ] Run release: `OpenToonzNext-Setup-1.0.0.exe` generato e allegato
- [ ] Smoke test installer su Windows pulito: installa, avvia, tema/timeline ok
- [ ] Q&A gate `docs/QA.md` aggiornato con evidenza CI: GO esplicito
- [ ] Solo dopo: merge `ui-modern → master` e release definitiva

## Stato CI noto (2026-12-22, head `a4c2f70`)

- Windows Build run 51077335433: **Failure** (6m45s, nessun artifact)
- Linux Build run 51077335421: **Failure** (Ubuntu clang + Fedora rossi,
  Ubuntu gcc cancellato a cascata)
- clang-format run 51077335399: **Failure** (53s)
- MacOS Build run 51077335472: **Failure infrastruttura** (runner macOS
  arm64 non acquisito / internal server error, non un errore di codice noto)

Esito: **NO-GO release 1.0.0 definitiva** finché Windows+Linux+format non
sono verdi. La preparazione 1.0 (note, checklist, workflow installer) è
pronta su `ui-modern`.
