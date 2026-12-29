#shader vertex
#version 460 core

// Chapter 71: a line around everything that is selected, with the same width everywhere
layout(location = 0) in vec3 aPos;

void main()
{
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out vec4 FragColor;

// Same texture units as TextureSlots in Commons.h
layout(binding = 12) uniform usampler2D u_Marks;       // 0 = nothing, see MakeMark() in SelectionPass.cpp
layout(binding = 13) uniform sampler2D u_MarksDepth;
layout(binding = 14) uniform sampler2D u_SceneDepth;

uniform vec4 u_Colors[3];
uniform float u_Width;          // In pixels
uniform float u_HiddenOpacity;

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 last = textureSize(u_Marks, 0) - 1;
    uint own = texelFetch(u_Marks, pixel, 0).r;

    // The nearest pixel around us with a higher mark. So the line is outside of the object
    int reach = int(ceil(u_Width));
    float nearest = u_Width + 1.0;
    uint mark = own;
    ivec2 from = pixel;
    for (int y = -reach; y <= reach; y++)
    {
        for (int x = -reach; x <= reach; x++)
        {
            ivec2 other = pixel + ivec2(x, y);
            if (any(lessThan(other, ivec2(0))) || any(greaterThan(other, last))) continue;
            uint found = texelFetch(u_Marks, other, 0).r;
            float away = length(vec2(x, y));
            if (found > own && away < nearest)
            {
                nearest = away;
                mark = found;
                from = other;
            }
        }
    }

    float opacity = clamp(u_Width + 0.5 - nearest, 0.0, 1.0);  // Soft at the outer side
    if (mark == own || opacity == 0.0)
        discard;

    // We are next to the object, so we ask for the depth of its pixel. If it is visible, both are the same
    if (texelFetch(u_MarksDepth, from, 0).r > texelFetch(u_SceneDepth, from, 0).r + 1e-6)
        opacity *= u_HiddenOpacity;

    vec4 color = u_Colors[(mark >> 24) - 1u];
    FragColor = vec4(color.rgb, color.a * opacity);
}
