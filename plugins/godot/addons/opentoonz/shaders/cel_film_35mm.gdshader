// Cel animation 35mm film look for Godot 4 (canvas_item, screen texture).
// Put on a full-screen ColorRect / CanvasLayer above the animation.
// Uniform names match ToonzFxGraph.to_shader_params() so the Toonz FX
// node tab drives this shader directly. Effects: gate weave, flicker,
// animated grain, dust/scratches, chromatic aberration, halftone,
// posterize, vignette, color adjust, soft blur.
shader_type canvas_item;

uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_linear;
uniform float blur_radius = 0.0;
uniform float glow_strength = 0.0;
uniform float glow_threshold = 0.7;
uniform float chromatic_amount = 0.004;
uniform float grain_amount = 0.25;
uniform float flicker_amount = 0.05;
uniform float gate_weave = 0.0015;
uniform float scratch_amount = 0.3;
uniform float vignette_amount = 0.45;
uniform float halftone_scale = 0.0;
uniform float halftone_angle = 0.4;
uniform float posterize_steps = 0.0;
uniform float saturation = 1.1;
uniform float contrast = 1.05;
uniform float brightness = 0.0;
uniform float scanline_amount = 0.0;
uniform float time_scale = 24.0; // film fps for grain/flicker steps

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

vec3 sample_screen(vec2 uv) {
    vec2 px = 1.0 / vec2(textureSize(screen_texture, 0));
    vec3 c = texture(screen_texture, uv).rgb;
    if (blur_radius > 0.01) {
        vec2 o = px * blur_radius;
        c = c * 0.4
            + texture(screen_texture, uv + vec2(o.x, 0.0)).rgb * 0.15
            + texture(screen_texture, uv - vec2(o.x, 0.0)).rgb * 0.15
            + texture(screen_texture, uv + vec2(0.0, o.y)).rgb * 0.15
            + texture(screen_texture, uv - vec2(0.0, o.y)).rgb * 0.15;
    }
    if (glow_strength > 0.01) {
        vec2 o = px * 6.0;
        vec3 g = texture(screen_texture, uv + vec2(o.x, o.y)).rgb
            + texture(screen_texture, uv - vec2(o.x, o.y)).rgb
            + texture(screen_texture, uv + vec2(o.x, -o.y)).rgb
            + texture(screen_texture, uv - vec2(o.x, -o.y)).rgb;
        g *= 0.25;
        float lum = dot(g, vec3(0.299, 0.587, 0.114));
        c += g * smoothstep(glow_threshold, 1.0, lum) * glow_strength;
    }
    return c;
}

void fragment() {
    float frame = floor(TIME * time_scale);
    vec2 uv = SCREEN_UV;
    // Gate weave: the whole frame wanders like film in the gate.
    uv += vec2(hash(vec2(frame, 1.0)) - 0.5, hash(vec2(frame, 2.0)) - 0.5)
        * gate_weave * 2.0;
    vec2 dir = uv - 0.5;
    vec3 col;
    col.r = sample_screen(uv + dir * chromatic_amount).r;
    col.g = sample_screen(uv).g;
    col.b = sample_screen(uv - dir * chromatic_amount).b;
    // Color adjust + posterize (cel steps).
    float lum = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(lum), col, saturation);
    col = (col - 0.5) * contrast + 0.5 + brightness;
    if (posterize_steps >= 2.0) {
        col = floor(col * posterize_steps) / posterize_steps;
    }
    // Halftone / screentone dots.
    if (halftone_scale > 1.0) {
        float s = sin(halftone_angle), co = cos(halftone_angle);
        vec2 grid = mat2(vec2(co, -s), vec2(s, co)) * SCREEN_UV * halftone_scale;
        float dot_mask = smoothstep(0.35, 0.65,
            length(fract(grid) - 0.5) + lum * 0.5);
        col *= mix(0.55, 1.0, dot_mask);
    }
    // Animated grain, stepped per film frame.
    float grain = hash(SCREEN_UV * vec2(1920.0, 1080.0) + frame * 17.0) - 0.5;
    col += grain * grain_amount * 0.35;
    // Vertical scratches + dust specks.
    float scratch = step(0.9985 - scratch_amount * 0.002,
        hash(vec2(floor(SCREEN_UV.x * 800.0), frame)));
    col += scratch * scratch_amount * 0.6;
    float dust = step(0.9995, hash(floor(SCREEN_UV * 400.0) + frame));
    col -= dust * scratch_amount * 0.5;
    // Exposure flicker.
    col *= 1.0 + (hash(vec2(frame, 7.0)) - 0.5) * flicker_amount * 2.0;
    // Scanlines (usually 0 for film, shared uniform with digital shader).
    col *= 1.0 - scanline_amount * 0.35
        * (0.5 + 0.5 * sin(SCREEN_UV.y * 1080.0 * 3.14159));
    // Vignette.
    float vig = smoothstep(0.95, 0.35, length(dir) * 1.6);
    col *= mix(1.0, vig, vignette_amount);
    COLOR = vec4(clamp(col, 0.0, 1.0), 1.0);
}
