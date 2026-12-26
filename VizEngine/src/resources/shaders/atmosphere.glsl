// Chapter 58c: what the shaders of the computed sky share. All lengths are in kilometers.
// SkyAtmosphere.cpp has some of these numbers too, for the color of the sunlight

const float PI = 3.14159265359;

// Distances from the center of the Earth
const float GROUND = 6360.0;
const float TOP = 6460.0;           // Above this there is almost no air
const float VIEWER = GROUND + 0.2;  // We always look from a height of 200 m

const float HORIZON = -acos(GROUND / VIEWER);  // Seen from there, it is a little below 0

// The tables, in the order in which they are made
layout(binding = 0) uniform sampler2D u_TransmittanceTable;
layout(binding = 1) uniform sampler2D u_ManyTable;
layout(binding = 2) uniform sampler2D u_SkyTable;

// How much of the light is lost per kilometer, at the height where there is the most of it
uniform vec3 u_AirScattering;
uniform vec3 u_OzoneAbsorption;
uniform vec3 u_HazeScattering;
uniform float u_HazeAbsorption;

uniform vec3 u_AtmosphereGround;  // Color of the ground
uniform vec3 u_SunDirection;      // Towards the sun
uniform vec3 u_SunColor;          // Above the air
uniform float u_SunRadius;        // As an angle, in radians

uniform vec3 u_SunsetColor;       // Has a brightness of 1
uniform float u_Sunset;           // 0 while the sun is high

// ============================================================================
// What is in the air
// ============================================================================

// Air and haze get thinner with the height. Ozone is a layer around 25 km
vec3 AirAt(float height)  { return u_AirScattering * exp(-height / 8.0); }
vec3 HazeAt(float height) { return u_HazeScattering * exp(-height / 1.2); }

vec3 LossAt(float height)
{
    vec3 ozone = u_OzoneAbsorption * max(1.0 - abs(height - 25.0) / 15.0, 0.0);
    float hazeAbsorption = u_HazeAbsorption * exp(-height / 1.2);
    return AirAt(height) + HazeAt(height) + ozone + hazeAbsorption;
}

// ============================================================================
// Distances along a ray. It starts at the radius r, and up is the cosine of its angle to the zenith
// ============================================================================
float DistanceToTop(float r, float up)
{
    return -r * up + sqrt(max(r * r * (up * up - 1.0) + TOP * TOP, 0.0));
}

// Negative if the ray does not hit the ground
float DistanceToGround(float r, float up)
{
    float d = r * r * (up * up - 1.0) + GROUND * GROUND;
    return (d < 0.0 || up >= 0.0) ? -1.0 : -r * up - sqrt(d);
}

// ============================================================================
// Table 1: how much light gets through from the top of the air
// ============================================================================

// x: distance to the top, from the shortest to the longest one. y: distance to the horizon.
// Most of the texels are near the horizon, where the values change fastest
vec2 TransmittanceUV(float r, float up)
{
    float longest = sqrt(TOP * TOP - GROUND * GROUND);
    float toHorizon = sqrt(max(r * r - GROUND * GROUND, 0.0));
    float low = TOP - r;
    float high = toHorizon + longest;
    return vec2((DistanceToTop(r, up) - low) / (high - low), toHorizon / longest);
}

vec3 Transmittance(float r, float up)
{
    return texture(u_TransmittanceTable, TransmittanceUV(r, up)).rgb;
}

// The sun is a disk, so it does not disappear behind the horizon at once
vec3 Sunlight(float r, float up)
{
    float horizon = -sqrt(max(1.0 - GROUND * GROUND / (r * r), 0.0));
    return Transmittance(r, up) * smoothstep(-u_SunRadius, u_SunRadius, up - horizon);
}

// ============================================================================
// Table 2: light that has scattered more than once
// ============================================================================
vec3 ManyTimes(float height, float sunUp)
{
    return texture(u_ManyTable, vec2(sunUp * 0.5 + 0.5, height / (TOP - GROUND))).rgb;
}

// ============================================================================
// The light that reaches us along a ray
// ============================================================================

// Which share goes from the sun into our direction. c is the cosine of the angle between the two
float AirPhase(float c)
{
    return 3.0 / (16.0 * PI) * (1.0 + c * c);
}

float HazePhase(float c)
{
    const float g = 0.8;  // Mostly forwards: the glow around the sun
    return 3.0 / (8.0 * PI) * (1.0 - g * g) * (1.0 + c * c)
        / ((2.0 + g * g) * pow(1.0 + g * g - 2.0 * g * c, 1.5));
}

// For sunlight of 1. forTable2: light goes equally into all directions, and table 2 is not ready yet.
// share: how much of a light that is 1 everywhere would scatter towards us
vec3 March(vec3 direction, vec3 sun, float height, int steps, bool forTable2, out vec3 share)
{
    vec3 start = vec3(0.0, GROUND + height, 0.0);
    float toGround = DistanceToGround(start.y, direction.y);
    float distance = toGround > 0.0 ? toGround : DistanceToTop(start.y, direction.y);

    float c = dot(direction, sun);
    float airPhase = forTable2 ? 1.0 / (4.0 * PI) : AirPhase(c);
    float hazePhase = forTable2 ? 1.0 / (4.0 * PI) : HazePhase(c);

    vec3 light = vec3(0.0);
    vec3 left = vec3(1.0);  // What gets through from the current point to us
    share = vec3(0.0);
    for (int i = 0; i < steps; ++i)
    {
        // Short steps near us, where the air is dense
        float from = float(i) / float(steps);
        float to = float(i + 1) / float(steps);
        if (!forTable2)
        {
            from *= from;
            to *= to;
        }

        vec3 point = start + direction * distance * 0.5 * (from + to);
        float r = length(point);
        float sunUp = dot(point, sun) / r;
        vec3 air = AirAt(r - GROUND);
        vec3 haze = HazeAt(r - GROUND);

        vec3 scattered = Sunlight(r, sunUp) * (air * airPhase + haze * hazePhase);
        if (!forTable2)
            scattered += ManyTimes(r - GROUND, sunUp) * (air + haze);

        // Light is also lost inside of the step. Never divide by 0: there may be no air at all
        vec3 loss = max(LossAt(r - GROUND), 1e-9);
        vec3 through = exp(-loss * distance * (to - from));
        vec3 collected = left * (1.0 - through) / loss;
        light += scattered * collected;
        share += (air + haze) * collected;
        left *= through;
    }

    if (toGround > 0.0)
    {
        float sunUp = dot(normalize(start + direction * distance), sun);
        light += left * Sunlight(GROUND, sunUp) * max(sunUp, 0.0) * u_AtmosphereGround / PI;
    }
    return light;
}

// ============================================================================
// Table 3: the whole sky, for one position of the sun
// ============================================================================

// x: angle to the side, away from the sun. y: height above the horizon, the ground is the lower half.
// Both are squares, so that most of the texels are near the sun and near the horizon
vec2 SkyUV(vec3 direction, bool isSky)
{
    float height = asin(clamp(direction.y, -1.0, 1.0)) - HORIZON;
    float y = isSky ? sqrt(max(height, 0.0) / (0.5 * PI - HORIZON))
                    : sqrt(max(-height, 0.0) / (0.5 * PI + HORIZON));

    float lengths = length(direction.xz) * length(u_SunDirection.xz);
    float c = dot(direction.xz, u_SunDirection.xz) / max(lengths, 1e-6);
    float x = sqrt(acos(clamp(c, -1.0, 1.0)) / PI);

    // From the center of a texel to the center of another one. Sky and ground never mix
    vec2 size = vec2(textureSize(u_SkyTable, 0));
    float middle = 0.5 * size.y;
    float row = isSky ? mix(middle + 0.5, size.y - 0.5, y) : mix(middle - 0.5, 0.5, y);
    return vec2(mix(0.5, size.x - 0.5, x), row) / size;
}

vec3 SkyDirection(vec2 pixel, vec2 size)
{
    float middle = 0.5 * size.y;
    bool isSky = pixel.y > middle;
    float y = isSky ? (pixel.y - middle - 0.5) / (middle - 1.0) : (middle - 0.5 - pixel.y) / (middle - 1.0);
    float height = HORIZON + (isSky ? y * y * (0.5 * PI - HORIZON) : -y * y * (0.5 * PI + HORIZON));

    float x = (pixel.x - 0.5) / (size.x - 1.0);
    float angle = PI * x * x;
    float sunLength = length(u_SunDirection.xz);
    vec2 sun = sunLength > 1e-6 ? u_SunDirection.xz / sunLength : vec2(1.0, 0.0);
    vec2 side = cos(angle) * sun + sin(angle) * vec2(-sun.y, sun.x);
    return vec3(cos(height) * side.x, sin(height), cos(height) * side.y);
}

// ============================================================================
// Not physics: a sunset in the color that somebody wants. The brightness stays
// ============================================================================
vec3 TintSunset(vec3 light, vec3 direction)
{
    float height = abs(asin(clamp(direction.y, -1.0, 1.0)));
    // Opposite the sun, rounding can give a little less than 0, and pow() would make NaN from it
    float towardsSun = pow(max(0.5 + 0.5 * dot(direction, u_SunDirection), 0.0), 4.0);
    float amount = u_Sunset * exp(-height / radians(14.0)) * mix(0.35, 1.0, towardsSun);
    return mix(light, u_SunsetColor * dot(light, vec3(0.2126, 0.7152, 0.0722)), amount);
}
