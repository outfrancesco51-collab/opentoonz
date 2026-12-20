# Core – Floating Point Buffers (Phase 2 preview)

## Goal

Move the entire internal image pipeline to floating-point so that:

- HDR and high-bit-depth workflows become possible
- Blending, blur, glow and color operations are free of banding
- Cel and 35mm film emulation shaders can work with proper linear light
- Export to EXR / ACES is first-class

## Planned types (tnzcore)

```cpp
struct TPixelF {
  float r, g, b, m;   // premultiplied or straight (configurable)
};

class TRasterFP : public TRaster {
public:
  // float32 storage, optional half-float path
  // tile support, cache integration, conversion from/to TRaster32 / TRasterCM32
};
```

## Integration points

- Renderer (SceneViewer, preview, final output)
- FX system (`stdfx`) – every node must accept and produce float
- Level storage (full-color levels first, then Toonz Raster with conversion)
- Color management via OpenColorIO

## Status

Documentation only for now. Implementation starts after UI foundation is stable.
