#shader vertex
#version 460 core

// Chapter 48: how much of the hemisphere above each pixel is open
layout(location = 0) in vec3 aPos;

void main()
{
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out float Occlusion;  // 1 = open, 0 = fully occluded

#include "view_position.glsl"

#define MAX_SAMPLES 64   // Must match SSAOEffect::MaxSamples

uniform mat4 u_Projection;
uniform vec3 u_Samples[MAX_SAMPLES];  // Points in the unit hemisphere around +z
uniform int u_SampleCount;
uniform float u_Radius;               // World units
uniform float u_Bias;                 // World units
uniform float u_Power;

const float PI = 3.14159265359;

// 16 different rotations, one for each pixel of a 4x4 block. Neighbors get very different ones
const int ROTATION[16] = int[](
     0,  8,  2, 10,
    12,  4, 14,  6,
     3, 11,  1,  9,
    15,  7, 13,  5
);

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 normal = texelFetch(u_NormalTexture, pixel, 0);
    if (normal.w < 0.5)
    {
        Occlusion = 1.0;  // Background
        return;
    }

    vec2 uv = gl_FragCoord.xy / vec2(textureSize(u_DepthTexture, 0));
    vec3 P = ViewPosition(uv);
    vec3 N = normalize(mat3(u_View) * normal.xyz);

    // Any two directions in the surface will do, since we rotate them anyway
    vec3 axis = abs(N.z) < 0.9 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 X = normalize(cross(axis, N));
    vec3 Y = cross(N, X);

    float angle = float(ROTATION[(pixel.y % 4) * 4 + pixel.x % 4]) / 16.0 * 2.0 * PI;
    vec3 T = cos(angle) * X + sin(angle) * Y;
    vec3 B = cross(N, T);
    mat3 TBN = mat3(T, B, N);

    float occluded = 0.0;
    for (int i = 0; i < u_SampleCount; ++i)
    {
        vec3 S = P + TBN * u_Samples[i] * u_Radius;

        // Where is this point on the screen?
        vec4 clip = u_Projection * vec4(S, 1.0);
        if (clip.w <= 0.0)
            continue;  // Behind the camera
        vec2 sampleUV = clip.xy / clip.w * 0.5 + 0.5;
        if (any(lessThan(sampleUV, vec2(0.0))) || any(greaterThan(sampleUV, vec2(1.0))))
            continue;  // Off screen: we know nothing, so it counts as open

        // The surface we see there hides the point if it is closer to the camera
        float surfaceZ = ViewPosition(sampleUV).z;
        if (surfaceZ < S.z + u_Bias)
            continue;

        // A surface far in front of P is another object, not something that covers P
        occluded += smoothstep(0.0, 1.0, u_Radius / max(abs(P.z - surfaceZ), 0.0001));
    }

    Occlusion = pow(1.0 - occluded / float(u_SampleCount), u_Power);
}
