#version 330 core
// cel_shadow -- hard-edged drop shadow of the cel layer onto the
// background, sampled from the layer alpha.  Cool-tinted, never blurred:
// a real cel shadow has a crisp edge.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_shadow_strength; // 0.30
uniform float u_shadow_offset;   // 5.0 px, down-right
in vec2 v_uv;
out vec4 frag_color;

void main() {
    vec4 src = texture(u_texture, v_uv);
    vec2 px = 1.0 / u_resolution;
    float shadow_alpha = texture(
        u_texture, v_uv - vec2(0.7, 0.7) * u_shadow_offset * px).a;
    float shadow = step(0.5, shadow_alpha) * u_shadow_strength
                 * (1.0 - src.a);
    vec3 rgb = mix(src.rgb, src.rgb * vec3(0.55, 0.55, 0.68), shadow);
    frag_color = vec4(rgb, max(src.a, shadow));
}
