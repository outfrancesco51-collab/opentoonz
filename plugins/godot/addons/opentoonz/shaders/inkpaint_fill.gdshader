// OpenToonz Ink & Paint preview shader for Godot 4 (canvas_item).
// Color-key fill preview: pixels close to key_color (within tolerance,
// like the Paint tool tolerance) are replaced by fill_color, ink lines
// above line_threshold stay untouched. Gap-close is approximated by
// dilating the fill mask. Real region fill on .pli levels runs in
// OpenToonz; this previews palette choices on textures in Godot.
shader_type canvas_item;

// Drawing to process (set by the dock / your code; TEXTURE builtin
// cannot be passed to helper functions in Godot 4 shaders).
uniform sampler2D source_texture : filter_linear, repeat_disable;

uniform vec4 key_color : source_color = vec4(1.0, 1.0, 1.0, 1.0);
uniform vec4 fill_color : source_color = vec4(0.98, 0.80, 0.66, 1.0);
uniform float tolerance : hint_range(0.0, 1.0) = 0.25;
uniform float line_threshold : hint_range(0.0, 1.0) = 0.45;
uniform float gap_close : hint_range(0.0, 4.0) = 1.0;

float fill_mask(sampler2D tex, vec2 uv) {
    vec4 c = texture(tex, uv);
    float lum = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    float dist = distance(c.rgb, key_color.rgb);
    float m = smoothstep(tolerance, tolerance * 0.5, dist);
    return m * step(line_threshold, lum) * c.a;
}

void fragment() {
    vec4 c = texture(source_texture, UV);
    float m = fill_mask(source_texture, UV);
    if (gap_close > 0.01) {
        vec2 px = gap_close / vec2(textureSize(source_texture, 0));
        m = max(m, fill_mask(source_texture, UV + vec2(px.x, 0.0)) * 0.9);
        m = max(m, fill_mask(source_texture, UV - vec2(px.x, 0.0)) * 0.9);
        m = max(m, fill_mask(source_texture, UV + vec2(0.0, px.y)) * 0.9);
        m = max(m, fill_mask(source_texture, UV - vec2(0.0, px.y)) * 0.9);
    }
    COLOR = vec4(mix(c.rgb, fill_color.rgb, m), c.a) * COLOR;
}
