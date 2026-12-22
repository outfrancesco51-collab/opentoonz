#version 330 core
// film_grain -- monochrome silver-halide grain, reseeded per frame.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_frame;
uniform float u_grain_strength; // 0.045
uniform float u_grain_size;     // 1.6 px clumps
in vec2 v_uv;
out vec4 frag_color;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

void main() {
    vec4 src = texture(u_texture, v_uv);
    vec2 cell = floor(v_uv * u_resolution / max(u_grain_size, 0.25));
    float grain = hash(cell + vec2(u_frame * 61.7, u_frame * 17.3)) - 0.5;
    float luma = dot(src.rgb, vec3(0.299, 0.587, 0.114));
    float midtone = 1.0 - abs(luma - 0.5) * 2.0;
    src.rgb += grain * u_grain_strength * (0.35 + 0.65 * midtone);
    frag_color = vec4(clamp(src.rgb, 0.0, 1.0), src.a);
}
