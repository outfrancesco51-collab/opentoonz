#version 330 core
// hello_fx cel shadow: offset, hard-edged shadow sampled from the alpha
// channel -- the flat drop shadow under a cel on the light table.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_shadow_strength; // 0..1
uniform float u_shadow_angle;    // radians
in vec2 v_uv;
out vec4 frag_color;

void main() {
    vec4 src = texture(u_texture, v_uv);
    vec2 offset = vec2(cos(u_shadow_angle), sin(u_shadow_angle))
                * (6.0 / u_resolution);
    float shadow_alpha = texture(u_texture, v_uv - offset).a;
    // Hard cel edge: threshold instead of a soft blur.
    float shadow = step(0.5, shadow_alpha) * u_shadow_strength
                 * (1.0 - src.a);
    vec3 rgb = mix(src.rgb, vec3(0.16, 0.14, 0.20), shadow);
    frag_color = vec4(rgb, max(src.a, shadow));
}
