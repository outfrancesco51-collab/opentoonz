#version 330 core
// rotoscope -- traced-over-live-action look for reference frames extracted
// with tools/extract_frames.py: flat posterized color areas, dark ink
// edges (Sobel on luma), slight per-frame line boil and paper grain.
// Pair with fx/presets/rotoscope.json.  It stylizes; it does not trace
// vectors -- the drawing is still the animator's job.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_frame;
uniform float u_levels;       // 5.0 posterize steps per channel
uniform float u_edge_strength; // 0.85 ink edge darkness
uniform float u_edge_width;   // 1.5 px Sobel sample distance
uniform float u_line_boil;    // 0.6 px per-frame wobble of the "drawing"
uniform float u_paper_grain;  // 0.03
uniform float u_saturation;   // 1.05
in vec2 v_uv;
out vec4 frag_color;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
    vec2 px = 1.0 / u_resolution;
    // Line boil: sample position jitters a fraction of a pixel per frame,
    // so edges crawl like a hand redrawing them (seeded, not swimming).
    vec2 boil = (vec2(hash(vec2(u_frame, 3.0)), hash(vec2(u_frame, 7.0)))
                 - 0.5) * u_line_boil * px;
    vec2 uv = v_uv + boil;
    vec4 src = texture(u_texture, uv);

    // Posterize to flat cel areas, then re-saturate slightly.
    vec3 flat_color = floor(src.rgb * u_levels + 0.5) / u_levels;
    float l = luma(flat_color);
    flat_color = mix(vec3(l), flat_color, u_saturation);

    // Sobel ink edge on luma.
    float d = u_edge_width;
    float tl = luma(texture(u_texture, uv + vec2(-d,  d) * px).rgb);
    float tc = luma(texture(u_texture, uv + vec2( 0.0,  d) * px).rgb);
    float tr = luma(texture(u_texture, uv + vec2( d,  d) * px).rgb);
    float ml = luma(texture(u_texture, uv + vec2(-d,  0.0) * px).rgb);
    float mr = luma(texture(u_texture, uv + vec2( d,  0.0) * px).rgb);
    float bl = luma(texture(u_texture, uv + vec2(-d, -d) * px).rgb);
    float bc = luma(texture(u_texture, uv + vec2( 0.0, -d) * px).rgb);
    float br = luma(texture(u_texture, uv + vec2( d, -d) * px).rgb);
    float gx = (tr + 2.0 * mr + br) - (tl + 2.0 * ml + bl);
    float gy = (tl + 2.0 * tc + tr) - (bl + 2.0 * bc + br);
    float edge = smoothstep(0.15, 0.6, length(vec2(gx, gy)));
    vec3 color = mix(flat_color, vec3(0.08, 0.07, 0.06),
                     edge * u_edge_strength);

    // Paper grain.
    float grain = hash(floor(v_uv * u_resolution / 1.5)
                       + vec2(u_frame * 31.7)) - 0.5;
    color += grain * u_paper_grain;

    frag_color = vec4(clamp(color, 0.0, 1.0), src.a);
}
