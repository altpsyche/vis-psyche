#shader vertex
#version 460 core

// Chapter 58c, table 3: the whole sky, without the disk of the sun
layout(location = 0) in vec3 aPos;

void main()
{
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out vec4 FragColor;

#include "atmosphere.glsl"

uniform vec3 u_NightColor;  // Black during the day
uniform float u_Brightness;

void main()
{
    vec3 direction = SkyDirection(gl_FragCoord.xy, vec2(192.0, 108.0));

    vec3 share;
    vec3 light = March(direction, u_SunDirection, VIEWER - GROUND, 32, false, share) * u_SunColor;
    light = TintSunset(light, direction);

    // Not physics either: brighter near the horizon, and darker on the ground
    float height = asin(direction.y);
    light += u_NightColor * (height > HORIZON ? 0.6 + 0.8 * exp(-max(height, 0.0) / radians(15.0)) : 0.3);

    FragColor = vec4(light * u_Brightness, 1.0);
}
