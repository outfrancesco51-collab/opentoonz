# Audio Timeline (Phase 3 preview)

## Goal

Make audio a first-class citizen in the timeline:

- Multi-track audio with high-quality waveforms
- Non-destructive editing (trim, split, slip, slide, fades, crossfades)
- Volume & pan automation
- Built-in DSP (EQ, compressor, reverb, time-stretch, pitch)
- Frame-accurate sync and improved lip-sync tools

## Relation to ModernTimeline

The `ModernTimeline` widget already contains Audio track placeholders.
When Phase 3 begins we will:

1. Feed real waveform data from the sound columns
2. Add automation lanes under each audio track
3. Implement the editing tools and DSP chain
4. Expose a clean mix-down / stem export path

## Status

Design documented. Implementation depends on ModernTimeline becoming the primary timeline view.
