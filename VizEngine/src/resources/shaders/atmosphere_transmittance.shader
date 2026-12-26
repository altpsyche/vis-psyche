#shader vertex
#version 460 core

// Chapter 58c, table 1: what gets through from the top of the air to a point
layout(location = 0) in vec3 aPos;

void main()
{
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out vec4 FragColor;

#include "atmosphere.glsl"

void main()
{
    // TransmittanceUV() backwards: from the texel to the radius and the direction
    vec2 uv = gl_FragCoord.xy / vec2(256.0, 64.0);
    float longest = sqrt(TOP * TOP - GROUND * GROUND);
    float toHorizon = longest * uv.y;
    float r = sqrt(toHorizon * toHorizon + GROUND * GROUND);
    float distance = mix(TOP - r, toHorizon + longest, uv.x);
    float up = (TOP * TOP - r * r - distance * distance) / (2.0 * r * distance);

    // Add up what is lost on the way
    const int STEPS = 40;
    vec3 loss = vec3(0.0);
    for (int i = 0; i < STEPS; ++i)
    {
        float t = distance * (float(i) + 0.5) / float(STEPS);
        float height = sqrt(r * r + t * t + 2.0 * r * t * up) - GROUND;
        loss += LossAt(height) * distance / float(STEPS);
    }
    FragColor = vec4(exp(-loss), 1.0);
}
