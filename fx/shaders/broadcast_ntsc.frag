#version 330 core
// broadcast_ntsc -- 1990 NTSC composite-video look (approximation):
// chroma bleed, dot crawl on saturated edges, scanlines, interlace
// shimmer and the famous NTSC hue drift ("Never Twice Same Color").
// This is a stylistic approximation, not a signal-accurate encoder.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_frame;
uniform float u_chroma_bleed;   // 2.0 px horizontal chroma smear
uniform float u_dot_crawl;      // 0.25
uniform float u_scanlines;      // 0.18
uniform float u_hue_drift;      // 0.03 radians of phase error
uniform float u_saturation;     // 1.08
in vec2 v_uv;
out vec4 frag_color;

vec3 rgb_to_yiq(vec3 c) {
    return vec3(dot(c, vec3(0.299, 0.587, 0.114)),
                dot(c, vec3(0.596, -0.274, -0.322)),
                dot(c, vec3(0.211, -0.523, 0.312)));
}
vec3 yiq_to_rgb(vec3 c) {
    return vec3(c.x + 0.956 * c.y + 0.619 * c.z,
                c.x - 0.272 * c.y - 0.647 * c.z,
                c.x - 1.106 * c.y + 1.703 * c.z);
}

void main() {
    vec2 px = 1.0 / u_resolution;
    // Luma stays sharp, chroma (I/Q) is smeared horizontally: composite
    // video had a fraction of luma bandwidth for color.
    vec3 center = rgb_to_yiq(texture(u_texture, v_uv).rgb);
    vec2 iq = center.yz;
    for (int i = 1; i <= 2; i++) {
        float w = 1.0 / float(i + 1);
        iq += rgb_to_yiq(texture(u_texture,
                     v_uv + vec2(float(i) * u_chroma_bleed, 0.0) * px).rgb).yz * w;
        iq += rgb_to_yiq(texture(u_texture,
                     v_uv - vec2(float(i) * u_chroma_bleed, 0.0) * px).rgb).yz * w;
    }
    iq /= 1.0 + 2.0 * (0.5 + 1.0 / 3.0);
    // Hue drift: rotate I/Q by the phase error, wobbling per frame.
    float phase = u_hue_drift * sin(u_frame * 0.11);
    mat2 rot = mat2(cos(phase), -sin(phase), sin(phase), cos(phase));
    iq = rot * iq * u_saturation;
    vec3 color = yiq_to_rgb(vec3(center.x, iq));

    // Dot crawl: checkerboard shimmer where chroma is strong.
    float chroma_mag = length(iq);
    float crawl = mod(floor(v_uv.x * u_resolution.x)
                    + floor(v_uv.y * u_resolution.y) + u_frame, 2.0) - 0.5;
    color += crawl * u_dot_crawl * chroma_mag * 0.25;

    // Scanlines + interlace field shimmer (480i heritage).
    float line = v_uv.y * u_resolution.y;
    color *= 1.0 - u_scanlines * (0.5 + 0.5 * sin(line * 3.14159265));
    color *= 1.0 - 0.03 * step(0.5, mod(line + u_frame, 2.0));

    frag_color = vec4(clamp(color, 0.0, 1.0),
                      texture(u_texture, v_uv).a);
}
