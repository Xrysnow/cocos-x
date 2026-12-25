#pragma once
namespace video::vt
{
	inline constexpr char fragment[] = R"(
#ifdef GL_ES
precision highp float;
#endif
layout(location=0) in vec4 v_fragmentColor;
layout(location=1) in vec2 v_texCoord;
layout(binding=1) uniform FSBlock {
    vec4 u_range;
    vec4 u_coeff;
};
layout(binding=2) uniform sampler2D u_texture;
layout(binding=3) uniform sampler2D u_texture1;
layout(location=0) out vec4 cc_FragColor;

void main()
{
    // Match point-sampled 4:2:0 on the unscaled reference grid.
    ivec2 size = textureSize(u_texture, 0);
    ivec2 p = clamp(ivec2(v_texCoord * vec2(size)), ivec2(0), size - 1);
    float y = (texelFetch(u_texture, p, 0).r - u_range.x) * u_range.y;
    vec2 uv = (texelFetch(u_texture1, p / 2, 0).rg - vec2(u_range.z)) * u_range.w;
    vec3 rgb = vec3(y + u_coeff.x * uv.y, y + dot(u_coeff.yz, uv), y + u_coeff.w * uv.x);
    cc_FragColor = v_fragmentColor * vec4(clamp(rgb, 0.0, 1.0), 1.0);
}
)";
}
