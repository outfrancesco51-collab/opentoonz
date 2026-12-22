#version 330 core
// halation -- red-orange glow bleeding from highlights through film base.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_halation_strength; // 0.35
uniform float u_halation_radius;   // 6.0 px
in vec2 v_uv;
out vec4 frag_color;

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 px = 1.0 / u_resolution;
    vec4 src = texture(u_texture, v_uv);
    float glow = 0.0;
    for (int i = 0; i < 8; i++) {
        float a = float(i) * 0.7853981;
        vec2 tap = v_uv + vec2(cos(a), sin(a)) * u_halation_radius * px;
        glow += smoothstep(0.65, 1.0, luma(texture(u_texture, tap).rgb));
    }
    glow /= 8.0;
    src.rgb += vec3(0.85, 0.22, 0.08) * glow * u_halation_strength
             * smoothstep(0.4, 0.9, luma(src.rgb));
    frag_color = vec4(clamp(src.rgb, 0.0, 1.0), src.a);
}
