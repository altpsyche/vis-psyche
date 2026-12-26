#shader vertex
#version 460 core

// Chapter 58c, table 2: light that has scattered more than once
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
    // x: height of the sun, y: height above the ground
    vec2 uv = gl_FragCoord.xy / 32.0;
    float sunUp = uv.x * 2.0 - 1.0;
    float height = uv.y * (TOP - GROUND);
    vec3 sun = vec3(sqrt(1.0 - sunUp * sunUp), sunUp, 0.0);

    // Average over directions that are spread evenly, in a spiral from pole to pole
    const int DIRECTIONS = 64;
    vec3 twice = vec3(0.0);
    vec3 again = vec3(0.0);
    for (int i = 0; i < DIRECTIONS; ++i)
    {
        float y = 1.0 - 2.0 * (float(i) + 0.5) / float(DIRECTIONS);
        float angle = 2.39996 * float(i);  // Golden angle
        float side = sqrt(1.0 - y * y);

        vec3 share;
        twice += March(vec3(side * cos(angle), y, side * sin(angle)), sun, height, 20, true, share) / float(DIRECTIONS);
        again += share / float(DIRECTIONS);
    }

    // Each further time gives the same share again: 1 + s + s^2 + s^3 + ... = 1 / (1 - s)
    FragColor = vec4(twice / (1.0 - again), 1.0);
}
