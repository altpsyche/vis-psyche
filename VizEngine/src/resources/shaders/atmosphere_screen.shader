#shader vertex
#version 460 core

// Chapter 58c: the background of the picture, with the disk of the sun
layout(location = 0) in vec3 aPos;

out vec3 v_Direction;

uniform mat4 u_InverseViewProjection;  // Without the position of the camera

void main()
{
    v_Direction = (u_InverseViewProjection * vec4(aPos.xy, 1.0, 1.0)).xyz;
    gl_Position = vec4(aPos.xy, 1.0, 1.0);  // The largest depth, behind everything
}


#shader fragment
#version 460 core

out vec4 FragColor;

in vec3 v_Direction;

#include "atmosphere.glsl"

// The real sun is brighter than its light by a factor of about 15000. That is too much for bloom
const float DISK_BRIGHTNESS = 8.0;

void main()
{
    vec3 direction = normalize(v_Direction);

    // The horizon and the edge of the sun are one pixel wide, so that they show no steps
    float height = asin(clamp(direction.y, -1.0, 1.0)) - HORIZON;
    float sky = clamp(height / fwidth(height) + 0.5, 0.0, 1.0);
    vec3 color = mix(texture(u_SkyTable, SkyUV(direction, false)).rgb,
                     texture(u_SkyTable, SkyUV(direction, true)).rgb, sky);

    float toSun = length(direction - u_SunDirection);  // Almost the angle, as it is small
    float edge = fwidth(toSun);
    float disk = 1.0 - smoothstep(u_SunRadius - edge, u_SunRadius + edge, toSun);
    vec3 sun = TintSunset(Transmittance(VIEWER, direction.y) * u_SunColor, direction);

    FragColor = vec4(color + sun * DISK_BRIGHTNESS * disk * sky, 1.0);
}
