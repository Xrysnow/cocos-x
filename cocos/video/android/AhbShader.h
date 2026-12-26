#pragma once

namespace video::ahb
{
	inline constexpr char alphaFragment[] = R"(
#ifdef GL_ES
precision highp float;
#endif
layout(location=0) in vec4 v_fragmentColor;
layout(location=1) in vec2 v_texCoord;
layout(binding=2) uniform sampler2D u_texture;
layout(binding=3) uniform sampler2D u_mask;
layout(location=0) out vec4 cc_FragColor;

void main()
{
    // The identity conversion exposes the unexpanded luma in G.
    vec3 rgb = texture(u_texture, v_texCoord).rgb;
    float coverage = texture(u_mask, v_texCoord).g;
    cc_FragColor = v_fragmentColor * vec4(rgb, coverage);
}
)";
}
