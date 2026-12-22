#version 330 core
// cel_35mm_1990 -- composite "shot on 35mm, cel animation, ~1990" pass.
//
// One pass combining, in optical order:
//   gate weave -> chromatic aberration -> halation -> cel shadow ->
//   flicker -> film grain -> vignette.
// Modular versions of each stage live beside this file for node graphs
// that want them separately.  Uniform names/defaults are shared with
// fx/presets/cel_camera_1990.json -- keep them in sync.
//
// Host contract: fullscreen quad, v_uv in [0,1], u_texture = composited
// frame, u_time in seconds, u_frame = integer frame counter (grain and
// flicker are seeded per frame so they do not swim between redraws).
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_time;
uniform float u_frame;

uniform float u_grain_strength;      // 0.045  silver-halide grain amount
uniform float u_grain_size;          // 1.6    grain clump size in pixels
uniform float u_halation_strength;   // 0.35   red glow around highlights
uniform float u_halation_radius;     // 6.0    halation blur radius, pixels
uniform float u_gate_weave;          // 0.6    frame registration wobble, px
uniform float u_flicker;             // 0.02   exposure flicker amount
uniform float u_vignette;            // 0.35   corner falloff
uniform float u_chromatic;           // 1.2    channel split at edges, px
uniform float u_shadow_strength;     // 0.30   cel drop-shadow darkness
uniform float u_shadow_offset;       // 5.0    cel shadow offset, px
uniform float u_warmth;              // 0.04   warm 1990 print-stock cast

in vec2 v_uv;
out vec4 frag_color;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 px = 1.0 / u_resolution;

    // Gate weave: the whole frame drifts a fraction of a pixel, slowly,
    // the way film sits differently in the gate every frame.
    vec2 weave = vec2(
        sin(u_time * 1.7) + 0.5 * sin(u_time * 4.3 + 1.3),
        cos(u_time * 1.3 + 0.7) + 0.5 * sin(u_time * 3.1)) / 1.5;
    vec2 uv = v_uv + weave * u_gate_weave * px;

    // Chromatic aberration: grows toward the corners, like a cheap
    // 1990 camera lens / a slightly misregistered telecine.
    vec2 from_center = uv - 0.5;
    float r2 = dot(from_center, from_center);
    vec2 ca = from_center * r2 * u_chromatic * px * 4.0;
    vec3 color;
    color.r = texture(u_texture, uv + ca).r;
    color.g = texture(u_texture, uv).g;
    color.b = texture(u_texture, uv - ca).b;
    float alpha = texture(u_texture, uv).a;

    // Halation: bright areas bleed red through the film base.  Cheap
    // 8-tap ring blur of the highlight mask, tinted deep red-orange.
    float halation = 0.0;
    for (int i = 0; i < 8; i++) {
        float a = float(i) * 0.7853981; // 45 degrees
        vec2 tap = uv + vec2(cos(a), sin(a)) * u_halation_radius * px;
        halation += smoothstep(0.65, 1.0, luma(texture(u_texture, tap).rgb));
    }
    halation /= 8.0;
    color += vec3(0.85, 0.22, 0.08) * halation * u_halation_strength
           * smoothstep(0.4, 0.9, luma(color));

    // Cel shadow: hard-edged offset alpha, the cel's shadow on the
    // background painting under the camera.
    float shadow_alpha = texture(
        u_texture, uv - vec2(0.7, 0.7) * u_shadow_offset * px).a;
    float shadow = step(0.5, shadow_alpha) * u_shadow_strength
                 * (1.0 - alpha);
    color = mix(color, color * vec3(0.55, 0.55, 0.68), shadow);

    // Warm print-stock cast, then exposure flicker (per frame, seeded).
    color *= vec3(1.0 + u_warmth, 1.0, 1.0 - u_warmth);
    float flicker = (hash(vec2(u_frame, 17.0)) - 0.5) * 2.0 * u_flicker;
    color *= 1.0 + flicker;

    // Film grain: monochrome, stronger in midtones, reseeded per frame.
    vec2 grain_uv = floor(v_uv * u_resolution / max(u_grain_size, 0.25));
    float grain = hash(grain_uv + vec2(u_frame * 61.7, u_frame * 17.3)) - 0.5;
    float midtone = 1.0 - abs(luma(color) - 0.5) * 2.0;
    color += grain * u_grain_strength * (0.35 + 0.65 * midtone);

    // Vignette.
    float vignette = smoothstep(0.95, 0.35, length(from_center) * 1.4142);
    color *= mix(1.0, vignette, u_vignette);

    frag_color = vec4(clamp(color, 0.0, 1.0), alpha);
}
