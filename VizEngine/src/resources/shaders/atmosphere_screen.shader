#shader vertex
#version 460 core

// Chapter 58c: the background of the picture, with the disk of the sun
// Chapter 58d: stars and the moon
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

// Chapter 58d
uniform float u_Night;           // 0 until the last sunlight is gone
uniform mat3 u_ToStars;          // The stars turn with the hour
uniform float u_Stars;
uniform float u_StarBrightness;
uniform float u_Twinkling;
uniform float u_Time;            // In seconds
uniform vec3 u_MoonColor;
uniform float u_MoonRadius;      // As an angle, in radians
uniform float u_MoonPhase;
uniform vec3 u_MoonRight;        // The lit side

const float MOON_BRIGHTNESS = 1.0;

// ============================================================================
// Stars: the sky is a cube with 40x40 cells on each side, and each cell has one star or none
// ============================================================================

// Four random numbers from 0 to 1 that are always the same for the same cell
vec4 Random(uvec3 cell)
{
    uint n = cell.x + cell.y * 40u + cell.z * 1600u;
    vec4 result;
    for (int i = 0; i < 4; ++i)
    {
        n = n * 747796405u + 2891336453u;
        uint word = ((n >> ((n >> 28) + 4u)) ^ n) * 277803737u;
        result[i] = float((word >> 22) ^ word) / 4294967295.0;
    }
    return result;
}

vec3 Stars(vec3 direction, float pixel)
{
    // The side of the cube, and where on it. z is the axis that points to this side
    vec3 size = abs(direction);
    int z = size.x > size.y && size.x > size.z ? 0 : (size.y > size.z ? 1 : 2);
    int x = (z + 1) % 3;
    int y = (z + 2) % 3;
    uint side = uint(z * 2) + (direction[z] < 0.0 ? 1u : 0u);

    // As angles, or the cells would be small in the corners
    vec2 position = atan(vec2(direction[x], direction[y]) / size[z]) / (0.25 * PI);
    vec2 cell = floor((position * 0.5 + 0.5) * 40.0);
    vec4 random = Random(uvec3(cell, side));
    vec4 look = Random(uvec3(cell, side + 6u));
    if (random.x >= u_Stars)
        return vec3(0.0);

    // Not at the edge of the cell, where the star would be cut
    vec2 center = tan(((cell + 0.2 + 0.6 * random.yz) / 40.0 * 2.0 - 1.0) * 0.25 * PI);
    vec3 star;
    star[x] = center.x;
    star[y] = center.y;
    star[z] = sign(direction[z]);
    star = normalize(star);

    // A smaller star would flicker while it moves from pixel to pixel
    float radius = max(1.5 * pixel, 0.0006);
    float shape = 1.0 - smoothstep(0.0, radius, length(direction - star));

    // Few bright ones, many weak ones, from orange to blue
    float brightness = 0.06 + 0.8 * pow(random.w, 5.0);
    float twinkle = 1.0 - u_Twinkling * (0.5 + 0.5 * sin(u_Time * (2.0 + 5.0 * look.x) + 2.0 * PI * look.y));
    return mix(vec3(1.0, 0.75, 0.55), vec3(0.65, 0.8, 1.0), look.z) * brightness * twinkle * shape;
}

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
    vec3 sunlight = TintSunset(Transmittance(VIEWER, direction.y) * u_SunColor, direction);

    color += sunlight * DISK_BRIGHTNESS * disk * sky;

    float pixel = length(fwidth(direction));  // Its size as an angle. Not inside of the if (Chapter 58d)
    if (u_Night > 0.0)
    {
        // On the disk, from -1 to 1. The moon is a ball, and the phase turns the light around it
        vec3 fromMoon = (direction + u_SunDirection) / u_MoonRadius;
        float fromCenter = length(fromMoon);
        float moon = 1.0 - smoothstep(1.0 - pixel / u_MoonRadius, 1.0 + pixel / u_MoonRadius, fromCenter);
        float x = dot(fromMoon, u_MoonRight);
        float z = sqrt(max(1.0 - fromCenter * fromCenter, 0.0));
        float toLight = 2.0 * u_MoonPhase - 1.0;
        float lit = smoothstep(0.0, 0.2, x * sqrt(1.0 - toLight * toLight) + z * toLight);

        // No star is in front of the dark part
        vec3 stars = Stars(u_ToStars * direction, pixel) * u_StarBrightness;
        vec3 night = mix(stars, u_MoonColor * MOON_BRIGHTNESS * lit, moon);
        color += night * Transmittance(VIEWER, direction.y) * u_Night * sky;
    }

    FragColor = vec4(color, 1.0);
}
