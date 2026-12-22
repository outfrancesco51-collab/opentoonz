#version 330 core
// vignette_chromatic -- corner falloff + edge-growing channel split.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_vignette;  // 0.35
uniform float u_chromatic; // 1.2 px at the corners
in vec2 v_uv;
out vec4 frag_color;

void main() {
    vec2 from_center = v_uv - 0.5;
    float r2 = dot(from_center, from_center);
    vec2 ca = from_center * r2 * u_chromatic / u_resolution * 4.0;
    vec3 color;
    color.r = texture(u_texture, v_uv + ca).r;
    color.g = texture(u_texture, v_uv).g;
    color.b = texture(u_texture, v_uv - ca).b;
    float alpha = texture(u_texture, v_uv).a;
    float vignette = smoothstep(0.95, 0.35, length(from_center) * 1.4142);
    color *= mix(1.0, vignette, u_vignette);
    frag_color = vec4(clamp(color, 0.0, 1.0), alpha);
}
