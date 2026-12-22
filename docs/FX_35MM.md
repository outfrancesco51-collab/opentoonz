# FX — 35mm 1990 cel, broadcast, rotoscoping

GLSL fragment shaders (`fx/shaders/`) and JSON presets (`fx/presets/`) for
the look of cel animation photographed on 35mm around 1990, then
telecined to broadcast. These are standalone shader/preset assets: the
host contract below is what a renderer (OpenToonz FX node, Godot plugin,
any fullscreen-quad pass) must provide. Wiring them into the C++ FX stack
is a separate step; nothing here claims that integration exists yet.

## Host contract

Every shader is `#version 330 core`, one fullscreen pass:

| Input | Meaning |
|---|---|
| `uniform sampler2D u_texture` | composited input frame |
| `uniform vec2 u_resolution` | frame size in pixels |
| `uniform float u_time` | seconds (gate weave) |
| `uniform float u_frame` | integer frame counter (grain/flicker/boil seeds) |
| `in vec2 v_uv` | `[0,1]` uv |
| `out vec4 frag_color` | result |

`u_frame` seeding matters: grain, flicker and line boil change per frame
but never swim between redraws of the same frame. All other uniforms are
tunables with defaults noted in each shader; presets set every tunable.

## Shaders

| Shader | Effect |
|---|---|
| `cel_35mm_1990.frag` | Composite, in optical order: gate weave → chromatic aberration → halation → cel shadow → warm cast → flicker → grain → vignette |
| `film_grain.frag` | Monochrome grain, stronger in midtones, per-frame reseed |
| `halation.frag` | Red-orange highlight bleed (8-tap ring blur of highlight mask) |
| `gate_weave_flicker.frag` | Sub-pixel frame wobble + exposure flicker |
| `vignette_chromatic.frag` | Corner falloff + edge-growing channel split |
| `cel_shadow.frag` | Hard-edged, cool-tinted drop shadow from layer alpha |
| `broadcast_ntsc.frag` | Chroma bleed, dot crawl, scanlines, interlace shimmer, hue drift (YIQ) |
| `broadcast_pal.frag` | Chroma bleed, Hanover bars, scanlines, 576i shimmer (YUV) |
| `rotoscope.frag` | Posterized flat areas, Sobel ink edges, line boil, paper grain |

The modular shaders exist so a node graph can order/omit stages; the
composite is the one-pass version for final render. Uniform names are
shared between composite and modules where the effect is the same.

Broadcast shaders are **stylistic approximations**, not signal-accurate
NTSC/PAL encoders: no subcarrier phase model, no comb filtering, no
cross-color/cross-luma beyond the dot-crawl/Hanover hints.

## Presets

```json
{
  "name": "cel_camera_1990",
  "label": "1990 Cel Camera (35mm)",
  "passes": [
    {"shader": "fx/shaders/cel_35mm_1990.frag",
     "uniforms": {"u_grain_strength": 0.045, "...": 0.0}}
  ]
}
```

| Preset | Chain |
|---|---|
| `cel_camera_1990.json` | `cel_35mm_1990` with 1990 defaults (grain 0.045, halation 0.35, weave 0.6px, flicker 0.02, vignette 0.35, chromatic 1.2px, cel shadow 0.30 @ 5px, warmth 0.04) |
| `broadcast_ntsc_1990.json` | NTSC composite look; apply **after** the cel camera preset |
| `broadcast_pal_1990.json` | PAL composite look; apply **after** the cel camera preset |
| `rotoscope.json` | Rotoscope stylization + suggested extraction settings (12 fps) |

`tests/test_fx_presets.py` enforces that every preset references an
existing shader, sets only declared non-host uniforms, and sets **all**
tunables — a preset fully determines the look, no hidden defaults.

## Rotoscoping workflow

```sh
# 1. Extract reference frames (12 fps = animating on twos)
python3 tools/extract_frames.py input.mp4 --out frames/ --fps 12
python3 tools/extract_frames.py input.mp4 --out frames/ --fps 12 --dry-run

# 2. Use frames/frame_000001.png ... as the reference level, draw over
#    them, and/or preview the traced look with fx/presets/rotoscope.json.
```

`tools/extract_frames.py` options: `--start/--end` (seconds or
`HH:MM:SS`), `--format png|jpg`, `--scale 1280:-2`, `--quality` (jpg
`-q:v`), `--overwrite`, `--ffmpeg PATH`, `--dry-run` (prints the exact
ffmpeg command, touches nothing, does not require ffmpeg). The rotoscope
shader stylizes reference frames; it does not vector-trace — the drawing
remains the animator's.

## Limits / not yet

- Shaders are not yet compiled by CI (no `glslangValidator` in this wave)
  nor wired into the OpenToonz C++ FX stack or the Godot plugin; they are
  validated structurally (host contract, preset↔uniform consistency).
- Halation/grain are single-pass approximations (ring blur, hash grain),
  chosen to run in one fullscreen pass without mip chains.
- No OCIO/color-management integration: values are display-referred.
