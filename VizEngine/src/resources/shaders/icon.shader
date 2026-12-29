#shader vertex
#version 460 core

#include "icon.glsl"


#shader fragment
#version 460 core

out vec4 FragColor;

in vec2 v_TexCoords;
flat in vec4 v_Color;

layout(binding = 12) uniform sampler2D u_DepthTexture;
layout(binding = 13) uniform sampler2D u_Image;

uniform float u_HiddenOpacity;

void main()
{
    // 0.5 is the edge of the icon. Everything up to 0.3 is a dark border, so it is visible on any background
    float field = texture(u_Image, v_TexCoords).r;
    float soft = 0.7 * fwidth(field);
    float inside = smoothstep(0.5 - soft, 0.5 + soft, field);
    float opacity = smoothstep(0.3 - soft, 0.3 + soft, field) * v_Color.a;

    if (gl_FragCoord.z > texelFetch(u_DepthTexture, ivec2(gl_FragCoord.xy), 0).r)
        opacity *= u_HiddenOpacity;
    FragColor = vec4(v_Color.rgb * inside, opacity);
}
