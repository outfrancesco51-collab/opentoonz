#version 330 core
// gate_weave_flicker -- frame registration wobble + exposure flicker,
// the two "this was really photographed frame by frame" tells.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_time;
uniform float u_frame;
uniform float u_gate_weave; // 0.6 px
uniform float u_flicker;    // 0.02
in vec2 v_uv;
out vec4 frag_color;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

void main() {
    vec2 weave = vec2(
        sin(u_time * 1.7) + 0.5 * sin(u_time * 4.3 + 1.3),
        cos(u_time * 1.3 + 0.7) + 0.5 * sin(u_time * 3.1)) / 1.5;
    vec4 src = texture(u_texture,
                       v_uv + weave * u_gate_weave / u_resolution);
    float flicker = (hash(vec2(u_frame, 17.0)) - 0.5) * 2.0 * u_flicker;
    src.rgb *= 1.0 + flicker;
    frag_color = vec4(clamp(src.rgb, 0.0, 1.0), src.a);
}
