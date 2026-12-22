# OpenToonz Next 1.0.0 (Fork)

> **This is a modernization fork** of the official OpenToonz project.
> Official upstream: [opentoonz/opentoonz](https://github.com/opentoonz/opentoonz)

## Vision of this fork

We are rewriting and expanding key parts of OpenToonz:

1. **Modern UI** – Clean dark-first interface, professional docking, better Timeline
2. **Floating-point Core** – Full float32 / HDR buffers + OpenColorIO
3. **Advanced FX & Shaders** – Extreme cel / 35mm film emulation + powerful node compositing
4. **Audio Timeline** – Full multi-track audio editing + DSP (no longer a hidden feature)
5. **Godot Plugin** – Use OpenToonz animation tools inside Godot via GDExtension

See the full plan in **[ROADMAP.md](ROADMAP.md)**.

### Current focus
Branch **`ui-modern`** – OpenToonz Next **1.0.0** in preparazione: tema moderno, Modern Timeline con celle/waveform reali, fondazione floating-point core, plugin Godot fase 1. Release Windows con installer `.exe`: vedi [docs/RELEASE_1.0.md](docs/RELEASE_1.0.md). Gate pre-main in [docs/QA.md](docs/QA.md): niente merge/release definitiva finché la CI non è verde.

## Documentation (this fork)

- [ROADMAP.md](ROADMAP.md) – Overall plan and phases
- [docs/DESIGN.md](docs/DESIGN.md) – Visual design system & color tokens
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) – Technical architecture
- [docs/UI_MODERNIZATION.md](docs/UI_MODERNIZATION.md) – Detailed UI phase plan
- [docs/RELEASE_1.0.md](docs/RELEASE_1.0.md) – Release 1.0.0 notes, .exe checklist, CI gate
- [docs/QA.md](docs/QA.md) – Advanced Q&A and pre-main go/no-go gate

---

## Original OpenToonz README (upstream)

## ⚠️ **Important**

**OFFICIAL SOURCE ONLY:** The only official websites for OpenToonz are [**opentoonz.github.io**](https://opentoonz.github.io/) and the upstream [GitHub repository](https://github.com/opentoonz/opentoonz). To ensure your security, please avoid downloading OpenToonz from any other domain, as there are no other official mirrors or partner sites.

[日本語](./doc/README_ja.md) [简体中文](./doc/README_chs.md)

## What is OpenToonz?

OpenToonz is a 2D animation software published by 
[DWANGO](http://dwango.co.jp/english/). It is based on **Toonz Studio
Ghibli Version**, originally developed in Italy by
[Digital Video, Inc.](http://www.toonz.com/), and customized by
[Studio Ghibli](http://www.ghibli.jp/) over many years of production.

## Program Requirements

Please refer to the OpenToonz site at <https://opentoonz.github.io/e/index.html>.

## Installation

Please download and install OpenToonz from the latest installer at <https://opentoonz.github.io/e/index.html>.

Older versions and unstable nightly builds are also available at <https://github.com/opentoonz/opentoonz/releases>.

## Development

- [Development checklist (draft)](./doc/development_checklist.md)
- [AI-assisted development checklist (draft)](./doc/ai_assisted_development_checklist.md)

## How to Build Locally

- [Windows](./doc/how_to_build_win.md)
- [macOS](./doc/how_to_build_macosx.md)
- [Linux](./doc/how_to_build_linux.md)
- [BSD](./doc/how_to_build_bsd.md)

For instructions on how to build stylesheets, please [see here](./doc/how_to_stylesheet.md).

## Licensing

- Files outside of the `thirdparty` and `stuff/library/mypaint brushes` directories are based on the Modified BSD License.
  - [modified BSD license](./LICENSE.txt).
  - Based on this license, this software may be used or changed freely for business or personal use.
- For files in the `thirdparty` directory:
  - Please consult with the licenses in the appropriate READMEs or source codes.
- For files in the `stuff/library/mypaint brushes` directory:
  - Please see the licenses in `stuff/library/mypaint brushes/Licenses.txt`.

### Special Thanks

This open-source program is developed from Toonz, a software originally created by Digital Video, S.p.A., Rome, Italy
