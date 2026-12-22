// Digital cel FX for Godot 4 (canvas_item, screen texture): the "effetti
// sparati" companion to cel_film_35mm. Bloom/glow, chromatic aberration,
// scanlines/CRT, posterize, saturation punch, sharpen-ish contrast.
// Uniform names match ToonzFxGraph.to_shader_params().
shader_type canvas_item;

uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_linear;
uniform float blur_radius = 0.0;
uniform float glow_strength = 0.8;
uniform float glow_threshold = 0.6;
uniform float chromatic_amount = 0.006;
uniform float grain_amount = 0.05;
uniform float flicker_amount = 0.0;
uniform float gate_weave = 0.0;
uniform float scratch_amount = 0.0;
uniform float vignette_amount = 0.25;
uniform float halftone_scale = 0.0;
uniform float halftone_angle = 0.4;
uniform float posterize_steps = 0.0;
uniform float saturation = 1.25;
uniform float contrast = 1.12;
uniform float brightness = 0.0;
uniform float scanline_amount = 0.2;
uniform float sharpen_amount : hint_range(0.0, 2.0) = 0.6;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void fragment() {
    vec2 uv = SCREEN_UV;
    vec2 px = 1.0 / vec2(textureSize(screen_texture, 0));
    vec2 dir = uv - 0.5;
    vec3 col;
    col.r = texture(screen_texture, uv + dir * chromatic_amount).r;
    col.g = texture(screen_texture, uv).g;
    col.b = texture(screen_texture, uv - dir * chromatic_amount).b;
    if (blur_radius > 0.01) {
        vec2 o = px * blur_radius;
        col = col * 0.4
            + texture(screen_texture, uv + vec2(o.x, 0.0)).rgb * 0.15
            + texture(screen_texture, uv - vec2(o.x, 0.0)).rgb * 0.15
            + texture(screen_texture, uv + vec2(0.0, o.y)).rgb * 0.15
            + texture(screen_texture, uv - vec2(0.0, o.y)).rgb * 0.15;
    }
    // Unsharp mask.
    vec3 soft = texture(screen_texture, uv + vec2(px.x * 2.0, 0.0)).rgb
        + texture(screen_texture, uv - vec2(px.x * 2.0, 0.0)).rgb
        + texture(screen_texture, uv + vec2(0.0, px.y * 2.0)).rgb
        + texture(screen_texture, uv - vec2(0.0, px.y * 2.0)).rgb;
    col += (col - soft * 0.25) * sharpen_amount;
    // Bloom: wide bright-pass taps.
    if (glow_strength > 0.01) {
        vec3 bloom = vec3(0.0);
        for (int i = 0; i < 8; i++) {
            float a = float(i) * 0.785398;
            vec2 o = vec2(cos(a), sin(a)) * px * 10.0;
            vec3 s = texture(screen_texture, uv + o).rgb;
            float l = dot(s, vec3(0.299, 0.587, 0.114));
            bloom += s * smoothstep(glow_threshold, 1.0, l);
        }
        col += bloom * 0.125 * glow_strength;
    }
    float lum = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(lum), col, saturation);
    col = (col - 0.5) * contrast + 0.5 + brightness;
    if (posterize_steps >= 2.0) {
        col = floor(col * posterize_steps) / posterize_steps;
    }
    if (halftone_scale > 1.0) {
        float s = sin(halftone_angle), co = cos(halftone_angle);
        vec2 grid = mat2(vec2(co, -s), vec2(s, co)) * SCREEN_UV * halftone_scale;
        float dot_mask = smoothstep(0.35, 0.65,
            length(fract(grid) - 0.5) + lum * 0.5);
        col *= mix(0.55, 1.0, dot_mask);
    }
    col += (hash(SCREEN_UV * 1920.0 + TIME * 60.0) - 0.5) * grain_amount * 0.2;
    col *= 1.0 - scanline_amount * 0.4
        * (0.5 + 0.5 * sin(SCREEN_UV.y * 1080.0 * 3.14159));
    float vig = smoothstep(0.95, 0.35, length(dir) * 1.6);
    col *= mix(1.0, vig, vignette_amount);
    COLOR = vec4(clamp(col, 0.0, 1.0), 1.0);
}
