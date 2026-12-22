// OpenToonz onion skin for Godot 4 (canvas_item).
// Draws the current cel over tinted previous/next drawings, like the
// OpenToonz onion-skin mode. Feed prev_texture / next_texture with the
// neighbouring drawings (e.g. from OpenToonzPlayer active cells) and set
// range/opacity from the Toonz-XSheet dock. Textures are optional:
// a missing neighbour simply contributes nothing.
shader_type canvas_item;

uniform sampler2D prev_texture : filter_linear, repeat_disable;
uniform sampler2D next_texture : filter_linear, repeat_disable;
uniform bool onion_enabled = true;
uniform float prev_opacity : hint_range(0.0, 1.0) = 0.45;
uniform float next_opacity : hint_range(0.0, 1.0) = 0.45;
uniform vec4 prev_tint : source_color = vec4(1.0, 0.25, 0.2, 1.0);
uniform vec4 next_tint : source_color = vec4(0.2, 0.85, 0.35, 1.0);
uniform bool tint_neighbours = true;
uniform float current_opacity : hint_range(0.0, 1.0) = 1.0;

void fragment() {
    vec4 current = texture(TEXTURE, UV);
    vec3 rgb = vec3(0.0);
    float alpha = 0.0;
    if (onion_enabled) {
        vec4 prev = texture(prev_texture, UV);
        vec4 nxt = texture(next_texture, UV);
        vec3 prev_rgb = tint_neighbours ? prev_tint.rgb : prev.rgb;
        vec3 next_rgb = tint_neighbours ? next_tint.rgb : nxt.rgb;
        float pa = prev.a * prev_opacity;
        float na = nxt.a * next_opacity;
        rgb = prev_rgb * pa + next_rgb * na * (1.0 - pa);
        alpha = pa + na * (1.0 - pa);
    }
    float ca = current.a * current_opacity;
    rgb = current.rgb * ca + rgb * (1.0 - ca);
    alpha = ca + alpha * (1.0 - ca);
    COLOR = vec4(rgb, alpha) * COLOR;
}
