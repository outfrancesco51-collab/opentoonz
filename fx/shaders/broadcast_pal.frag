#version 330 core
// broadcast_pal -- 1990 PAL composite-video look (approximation):
// chroma bleed, Hanover bars (alternating-line phase error), scanlines
// and 576i interlace shimmer.  PAL's line-alternating phase cancels hue
// drift into striped saturation instead -- that stripe is the tell.
// Stylistic approximation, not a signal-accurate encoder.
uniform sampler2D u_texture;
uniform vec2  u_resolution;
uniform float u_frame;
uniform float u_chroma_bleed; // 2.0 px horizontal chroma smear
uniform float u_hanover;      // 0.06 alternating-line saturation error
uniform float u_scanlines;    // 0.16
uniform float u_saturation;   // 1.04
in vec2 v_uv;
out vec4 frag_color;

vec3 rgb_to_yuv(vec3 c) {
    return vec3(dot(c, vec3(0.299, 0.587, 0.114)),
                dot(c, vec3(-0.14713, -0.28886, 0.436)),
                dot(c, vec3(0.615, -0.51499, -0.10001)));
}
vec3 yuv_to_rgb(vec3 c) {
    return vec3(c.x + 1.13983 * c.z,
                c.x - 0.39465 * c.y - 0.58060 * c.z,
                c.x + 2.03211 * c.y);
}

void main() {
    vec2 px = 1.0 / u_resolution;
    vec3 center = rgb_to_yuv(texture(u_texture, v_uv).rgb);
    vec2 uv_chroma = center.yz;
    for (int i = 1; i <= 2; i++) {
        float w = 1.0 / float(i + 1);
        uv_chroma += rgb_to_yuv(texture(u_texture,
                     v_uv + vec2(float(i) * u_chroma_bleed, 0.0) * px).rgb).yz * w;
        uv_chroma += rgb_to_yuv(texture(u_texture,
                     v_uv - vec2(float(i) * u_chroma_bleed, 0.0) * px).rgb).yz * w;
    }
    uv_chroma /= 1.0 + 2.0 * (0.5 + 1.0 / 3.0);

    // Hanover bars: V phase alternates per line, so a phase error shows
    // as alternating saturated/desaturated stripes, flipping each field.
    float line = floor(v_uv.y * u_resolution.y);
    float parity = mod(line + u_frame, 2.0) * 2.0 - 1.0;
    uv_chroma *= u_saturation * (1.0 + parity * u_hanover);

    vec3 color = yuv_to_rgb(vec3(center.x, uv_chroma));
    color *= 1.0 - u_scanlines
           * (0.5 + 0.5 * sin(v_uv.y * u_resolution.y * 3.14159265));
    color *= 1.0 - 0.025 * step(0.5, mod(line + u_frame, 2.0));

    frag_color = vec4(clamp(color, 0.0, 1.0),
                      texture(u_texture, v_uv).a);
}
