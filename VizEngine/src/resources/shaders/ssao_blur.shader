#shader vertex
#version 460 core

// Chapter 48: removes the 4x4 pattern of ssao.shader, but does not blur across object edges
layout(location = 0) in vec3 aPos;

void main()
{
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out float Occlusion;

#include "view_position.glsl"

layout(binding = 0) uniform sampler2D u_OcclusionTexture;
uniform float u_MaxDistance;  // Points further than this from our surface do not count

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 size = textureSize(u_OcclusionTexture, 0);
    vec4 normal = texelFetch(u_NormalTexture, pixel, 0);
    if (normal.w < 0.5)
    {
        Occlusion = 1.0;
        return;
    }

    vec3 P = ViewPosition(gl_FragCoord.xy / vec2(size));
    vec3 N = normalize(mat3(u_View) * normal.xyz);

    float sum = 0.0;
    float weightSum = 0.0;
    for (int y = -2; y <= 2; ++y)
    {
        for (int x = -2; x <= 2; ++x)
        {
            ivec2 other = clamp(pixel + ivec2(x, y), ivec2(0), size - 1);

            // Half weight on the border: 0.5 + 1 + 1 + 1 + 0.5 = 4 pixels, the size of the pattern
            float weight = (abs(x) == 2 ? 0.5 : 1.0) * (abs(y) == 2 ? 0.5 : 1.0);

            // Distance to the plane of our surface, so a floor seen at a flat angle still counts as one surface
            vec3 Q = ViewPosition((vec2(other) + 0.5) / vec2(size));
            weight *= max(1.0 - abs(dot(N, Q - P)) / u_MaxDistance, 0.0);

            sum += texelFetch(u_OcclusionTexture, other, 0).r * weight;
            weightSum += weight;
        }
    }

    // Our own pixel always has weight 1, so this never divides by zero
    Occlusion = sum / weightSum;
}
