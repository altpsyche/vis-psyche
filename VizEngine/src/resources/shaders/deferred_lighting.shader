#shader vertex
#version 460 core

// Chapter 47: lights every G-buffer pixel once, in screen space
layout(location = 0) in vec3 aPos;

void main()
{
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out vec4 FragColor;

// Units 0-4 hold the material textures in the forward shader. Here they hold the G-buffer, 3 stays free
layout(binding = 0) uniform sampler2D u_GAlbedo;
layout(binding = 1) uniform sampler2D u_GNormal;
layout(binding = 2) uniform sampler2D u_GMaterial;
layout(binding = 4) uniform sampler2D u_GEmissive;
layout(binding = 12) uniform sampler2D u_DepthTexture;

uniform mat4 u_InvViewProjection;
uniform mat4 u_LightSpaceMatrix;

// Camera, lights, shadows, IBL and the BRDF
#include "pbr_lighting.glsl"

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);

    // Background, or an object that is drawn forward later
    vec4 material = texelFetch(u_GMaterial, pixel, 0);
    if (material.a < 0.5)
        discard;

    // World position from the pixel and its depth
    float depth = texelFetch(u_DepthTexture, pixel, 0).r;
    vec2 uv = gl_FragCoord.xy / vec2(textureSize(u_DepthTexture, 0));
    vec4 worldPos = u_InvViewProjection * vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
    worldPos /= worldPos.w;

    Surface surface;
    surface.WorldPos = worldPos.xyz;
    surface.Normal = normalize(texelFetch(u_GNormal, pixel, 0).xyz);
    surface.Albedo = pow(texelFetch(u_GAlbedo, pixel, 0).rgb, vec3(2.2));
    surface.Metallic = material.b;
    surface.Roughness = material.r;
    surface.AO = material.g;
    surface.Emissive = texelFetch(u_GEmissive, pixel, 0).rgb;
    surface.FragPosLightSpace = u_LightSpaceMatrix * worldPos;

    FragColor = vec4(ComputeLighting(surface), 1.0);
}
