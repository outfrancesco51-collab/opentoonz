// OpenToonz Cleanup preview shader for Godot 4 (canvas_item).
// Approximates the Cleanup room on a scanned drawing texture: threshold
// to line art, despeckle (3x3 majority), line darken/thicken, contrast.
// It is a preview/parameter shader: production cleanup of .pli levels
// still runs in OpenToonz.
shader_type canvas_item;

// Drawing to process (set by the dock / your code; TEXTURE builtin
// cannot be passed to helper functions in Godot 4 shaders).
uniform sampler2D source_texture : filter_linear, repeat_disable;

uniform float threshold : hint_range(0.0, 1.0) = 0.65;
uniform float softness : hint_range(0.001, 0.5) = 0.08;
uniform float despeckle : hint_range(0.0, 1.0) = 0.5;
uniform float line_thickness : hint_range(0.0, 3.0) = 1.0;
uniform float contrast : hint_range(0.0, 3.0) = 1.2;
uniform vec4 line_color : source_color = vec4(0.05, 0.05, 0.08, 1.0);
uniform bool transparent_background = true;

float ink_at(sampler2D tex, vec2 uv) {
    vec4 c = texture(tex, uv);
    float lum = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    return smoothstep(threshold + softness, threshold - softness, lum) * c.a;
}

void fragment() {
    vec2 px = 1.0 / vec2(textureSize(source_texture, 0));
    float ink = ink_at(source_texture, UV);
    // Despeckle: isolated ink pixels with few ink neighbours fade out.
    float neighbours = 0.0;
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            if (x == 0 && y == 0) { continue; }
            neighbours += ink_at(source_texture, UV + vec2(float(x), float(y)) * px);
        }
    }
    float isolated = 1.0 - smoothstep(0.5, 2.5, neighbours);
    ink *= 1.0 - isolated * despeckle;
    // Thicken: dilate ink by sampling a ring at line_thickness pixels.
    if (line_thickness > 0.01) {
        float ring = 0.0;
        ring = max(ring, ink_at(source_texture, UV + vec2(px.x, 0.0) * line_thickness));
        ring = max(ring, ink_at(source_texture, UV - vec2(px.x, 0.0) * line_thickness));
        ring = max(ring, ink_at(source_texture, UV + vec2(0.0, px.y) * line_thickness));
        ring = max(ring, ink_at(source_texture, UV - vec2(0.0, px.y) * line_thickness));
        ink = max(ink, ring * 0.85);
    }
    ink = clamp((ink - 0.5) * contrast + 0.5, 0.0, 1.0);
    vec4 bg = transparent_background ? vec4(0.0) : vec4(1.0, 1.0, 1.0, 1.0);
    COLOR = mix(bg, vec4(line_color.rgb, 1.0), ink) * COLOR;
}
