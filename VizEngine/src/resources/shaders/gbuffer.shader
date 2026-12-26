#shader vertex
#version 460 core

// Chapter 47: writes the material of opaque objects into the G-buffer
layout(location = 0) in vec4 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec2 aTexCoords;
layout(location = 4) in vec3 aTangent;
layout(location = 5) in vec3 aBitangent;

out vec3 v_Normal;
out vec2 v_TexCoords;
out vec3 v_Color;
out mat3 v_TBN;

uniform mat4 u_Model;
uniform mat3 u_NormalMatrix;
uniform mat4 u_View;
uniform mat4 u_Projection;

// The outlines draw the object again with defaultlit.shader and compare depths (Chapter 32),
// so both must compute the same position bit for bit (Chapter 45)
invariant gl_Position;

void main()
{
    vec4 worldPos = u_Model * aPos;

    v_Normal = u_NormalMatrix * aNormal;
    v_TexCoords = aTexCoords;
    v_Color = aColor.rgb;

    // Same TBN as defaultlit.shader (Chapter 34)
    vec3 T = normalize(mat3(u_Model) * aTangent);
    vec3 B = normalize(mat3(u_Model) * aBitangent);
    vec3 N = normalize(u_NormalMatrix * aNormal);
    v_TBN = mat3(T, B, N);

    gl_Position = u_Projection * u_View * vec4(worldPos.xyz, 1.0);
}


#shader fragment
#version 460 core

// Must match the reads in deferred_lighting.shader
layout(location = 0) out vec4 AlbedoOut;    // rgb = albedo (gamma-encoded), a = 1
layout(location = 1) out vec4 NormalOut;    // xyz = world-space normal, w = 1 (same as the prepass)
layout(location = 2) out vec4 MaterialOut;  // r = roughness, g = AO, b = metallic, a = 1: light this pixel
layout(location = 3) out vec4 EmissiveOut;  // rgb = emissive (linear), a = 1

in vec3 v_Normal;
in vec2 v_TexCoords;
in vec3 v_Color;
in mat3 v_TBN;

// Same uniforms and texture units as defaultlit.shader
uniform vec3 u_Albedo;
uniform float u_Metallic;
uniform float u_Roughness;
uniform float u_AO;
uniform vec3 u_EmissiveFactor;

#include "alpha_test.glsl"  // Also has the albedo texture
layout(binding = 1) uniform sampler2D u_NormalTexture;
uniform bool u_UseNormalMap;
layout(binding = 2) uniform sampler2D u_MetallicRoughnessTexture;
uniform bool u_UseMetallicRoughnessTexture;
layout(binding = 3) uniform sampler2D u_AOTexture;
uniform bool u_UseAOTexture;
layout(binding = 4) uniform sampler2D u_EmissiveTexture;
uniform bool u_UseEmissiveTexture;

void main()
{
    TestAlpha(v_TexCoords);

    vec3 N = normalize(v_Normal);
    if (u_UseNormalMap)
    {
        vec3 normalMap = texture(u_NormalTexture, v_TexCoords).rgb * 2.0 - 1.0;
        N = normalize(v_TBN * normalMap);
    }
    if (!gl_FrontFacing)
        N = -N;

    vec3 albedo = u_Albedo * v_Color;
    if (u_UseAlbedoTexture)
        albedo *= texture(u_AlbedoTexture, v_TexCoords).rgb;  // The GPU decodes sRGB (Chapter 56b)

    float metallic = u_Metallic;
    float roughness = u_Roughness;
    if (u_UseMetallicRoughnessTexture)
    {
        vec3 mr = texture(u_MetallicRoughnessTexture, v_TexCoords).rgb;
        roughness = max(roughness * mr.g, 0.05);
        metallic *= mr.b;
    }

    float ao = u_AO;
    if (u_UseAOTexture)
        ao *= texture(u_AOTexture, v_TexCoords).r;

    vec3 emissive = u_EmissiveFactor;
    if (u_UseEmissiveTexture)
        emissive *= texture(u_EmissiveTexture, v_TexCoords).rgb;

    // 8 bits are too few for dark linear colors. Gamma encoding spends more of them there
    AlbedoOut = vec4(pow(albedo, vec3(1.0 / 2.2)), 1.0);
    NormalOut = vec4(N, 1.0);
    MaterialOut = vec4(roughness, ao, metallic, 1.0);
    EmissiveOut = vec4(emissive, 1.0);
}
