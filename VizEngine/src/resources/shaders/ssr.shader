#shader vertex
#version 460 core

// Chapter 49: what a mirror at each pixel would show, as far as it is on the screen
layout(location = 0) in vec3 aPos;

void main()
{
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

// rgb = reflected color * a, a = how far to trust it (0 = nothing found).
// Multiplied, so that a blur over found and missing pixels has the right color
out vec4 Reflection;

#include "view_position.glsl"

layout(binding = 0) uniform sampler2D u_LastColor;  // The lit scene, one frame ago

uniform mat4 u_Projection;
uniform mat4 u_ViewToLastClip;  // From view space now to clip space in the last frame
uniform int u_StepCount;
uniform float u_MaxDistance;    // World units
uniform float u_Thickness;      // World units

const int REFINE_STEPS = 6;
const float EDGE_FADE = 0.1;    // Part of the screen

// 16 different offsets for a 4x4 block, as in ssao.shader
const int OFFSET[16] = int[](
     0,  8,  2, 10,
    12,  4, 14,  6,
     3, 11,  1,  9,
    15,  7, 13,  5
);

// "Screen" means xy = texture coordinates, z = the value in the depth buffer
vec3 ViewToScreen(vec3 position)
{
    vec4 clip = u_Projection * vec4(position, 1.0);
    return clip.xyz / clip.w * 0.5 + 0.5;
}

vec3 ScreenToView(vec3 screen)
{
    vec4 position = u_InvProjection * vec4(screen * 2.0 - 1.0, 1.0);
    return position.xyz / position.w;
}

// Unfiltered: between a near object and the background, a filtered depth would be a surface that does not exist
float DepthAt(vec2 uv)
{
    ivec2 size = textureSize(u_DepthTexture, 0);
    return texelFetch(u_DepthTexture, clamp(ivec2(uv * vec2(size)), ivec2(0), size - 1), 0).r;
}

bool IsBehind(vec3 screen)
{
    float depth = DepthAt(screen.xy);
    return depth < 1.0 && screen.z > depth;  // 1 = background, nothing is behind it
}

// Follow the ray from a to b, both in screen space. Returns true and the point where it goes into a surface
bool Trace(vec3 a, vec3 b, float jitter, out vec3 hit)
{
    float previous = 0.0;
    bool wasBehind = false;

    for (int i = 1; i <= u_StepCount; ++i)
    {
        float t = (float(i) - jitter) / float(u_StepCount);
        bool behind = IsBehind(mix(a, b, t));

        if (behind && !wasBehind)
        {
            // It went behind something since the last step. Halve the interval to find where
            float front = previous;
            float back = t;
            for (int k = 0; k < REFINE_STEPS; ++k)
            {
                float middle = 0.5 * (front + back);
                if (IsBehind(mix(a, b, middle)))
                    back = middle;
                else
                    front = middle;
            }
            hit = mix(a, b, back);

            // Far behind the surface: the ray passes behind an object and does not touch it
            float surfaceZ = ScreenToView(vec3(hit.xy, DepthAt(hit.xy))).z;
            if (surfaceZ - ScreenToView(hit).z < u_Thickness)
                return true;
        }

        previous = t;
        wasBehind = behind;
    }
    return false;
}

void main()
{
    Reflection = vec4(0.0);

    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 normal = texelFetch(u_NormalTexture, pixel, 0);
    if (normal.w < 0.5)
        return;  // Background

    vec2 size = vec2(textureSize(u_DepthTexture, 0));
    vec3 P = ViewPosition(gl_FragCoord.xy / size);
    vec3 N = normalize(mat3(u_View) * normal.xyz);
    vec3 R = reflect(normalize(P), N);

    // All of a pixel has one depth, so the ray would hit the surface it starts from.
    // Start higher by the size of two pixels, which grows with the distance
    float pixelSize = -P.z * 2.0 / (u_Projection[1][1] * size.y);
    vec3 start = P + N * 2.0 * pixelSize;

    // A ray towards the camera must end before the near plane, where the projection flips
    float rayLength = u_MaxDistance;
    float nearZ = ScreenToView(vec3(0.5, 0.5, 0.0)).z;
    if (R.z > 0.0)
        rayLength = min(rayLength, 0.99 * (nearZ - start.z) / R.z);
    if (rayLength <= 0.0)
        return;

    // A straight line stays straight in the projection, its depth included.
    // So two points are enough, and all steps between them have the same length on the screen
    vec3 a = ViewToScreen(start);
    vec3 b = ViewToScreen(start + R * rayLength);

    // Cut it at the edge of the screen, so that no step is wasted outside
    vec2 delta = b.xy - a.xy;
    vec2 room = mix(a.xy, 1.0 - a.xy, greaterThan(delta, vec2(0.0))) / max(abs(delta), vec2(1e-6));
    b = mix(a, b, clamp(min(room.x, room.y), 0.0, 1.0));

    float jitter = float(OFFSET[(pixel.y % 4) * 4 + pixel.x % 4]) / 16.0;
    vec3 hit;
    if (!Trace(a, b, jitter, hit))
        return;

    // Where was this point in the last frame?
    vec3 hitView = ScreenToView(hit);
    vec4 lastClip = u_ViewToLastClip * vec4(hitView, 1.0);
    if (lastClip.w <= 0.0)
        return;
    vec2 lastUV = lastClip.xy / lastClip.w * 0.5 + 0.5;

    // Fade out before the edge of the screen and before the end of the ray
    vec2 fade = smoothstep(vec2(0.0), vec2(EDGE_FADE), min(lastUV, 1.0 - lastUV));
    float confidence = fade.x * fade.y
        * (1.0 - smoothstep(0.8, 1.0, distance(hitView, P) / u_MaxDistance));

    // Each frame reads the last one, so a single broken pixel would stay forever and spread
    vec3 color = texture(u_LastColor, lastUV).rgb;
    if (any(isnan(color)) || any(isinf(color)))
        return;

    Reflection = vec4(color, 1.0) * confidence;
}
