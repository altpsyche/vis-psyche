#shader vertex
#version 460 core

// Match existing Mesh vertex layout (see Mesh.cpp)
layout(location = 0) in vec4 aPos;       // Position (vec4)
layout(location = 1) in vec3 aNormal;    // Normal (vec3)
layout(location = 2) in vec4 aColor;     // Color (vec4) - tints the albedo (Chapter 52b)
layout(location = 3) in vec2 aTexCoords; // TexCoords (vec2)
layout(location = 4) in vec3 aTangent;   // Tangent (vec3) - Chapter 34: Normal Mapping
layout(location = 5) in vec3 aBitangent; // Bitangent (vec3) - Chapter 34: Normal Mapping

out vec3 v_WorldPos;
out vec3 v_Normal;
out vec2 v_TexCoords;
out vec3 v_Color;
out vec4 v_FragPosLightSpace;  // Position in light space for shadow mapping
out mat3 v_TBN;                // Tangent-Bitangent-Normal matrix (Chapter 34)

uniform mat4 u_Model;
uniform mat3 u_NormalMatrix;      // Pre-computed: transpose(inverse(mat3(model)))
uniform mat4 u_View;
uniform mat4 u_Projection;
uniform mat4 u_LightSpaceMatrix;  // Light's projection * view

// Chapter 45: the depth prepass draws the same position, and its depth must match ours bit for bit
invariant gl_Position;

void main()
{
    // Transform position to world space
    vec4 worldPos = u_Model * aPos;
    v_WorldPos = worldPos.xyz;

    // Transform normal to world space (use normal matrix for non-uniform scaling)
    v_Normal = u_NormalMatrix * aNormal;

    // Pass through texture coordinates
    v_TexCoords = aTexCoords;
    v_Color = aColor.rgb;

    // Transform position to light space for shadow mapping
    v_FragPosLightSpace = u_LightSpaceMatrix * worldPos;

    // Build TBN matrix for normal mapping (Chapter 34)
    // Tangents lie in the surface, so they follow the model matrix; only the normal needs the normal matrix
    vec3 T = normalize(mat3(u_Model) * aTangent);
    vec3 B = normalize(mat3(u_Model) * aBitangent);
    vec3 N = normalize(u_NormalMatrix * aNormal);
    v_TBN = mat3(T, B, N);

    gl_Position = u_Projection * u_View * vec4(v_WorldPos, 1.0);
}


#shader fragment
#version 460 core

out vec4 FragColor;

in vec3 v_WorldPos;
in vec3 v_Normal;
in vec2 v_TexCoords;
in vec3 v_Color;
in vec4 v_FragPosLightSpace;
in mat3 v_TBN;  // Tangent-Bitangent-Normal matrix (Chapter 34)

// ============================================================================
// Material Parameters
// ============================================================================
uniform vec3 u_Albedo;           // Base color (or tint if using texture)
uniform float u_Metallic;        // 0 = dielectric, 1 = metal
uniform float u_Roughness;       // 0 = smooth, 1 = rough
uniform float u_AO;              // Ambient occlusion

// Every sampler gets its own fixed texture unit (same numbers as TextureSlots in Commons.h).
// Without this they all default to unit 0, and a samplerCube and a sampler2D on one unit is a GL error at draw time.

// Albedo/Base color texture, opacity and cutoff (Chapter 52b)
#include "alpha_test.glsl"

// Normal map (Chapter 34: Normal Mapping)
layout(binding = 1) uniform sampler2D u_NormalTexture;
uniform bool u_UseNormalMap;

// glTF material maps: roughness in G and metalness in B scale u_Roughness and u_Metallic, occlusion in R scales u_AO
layout(binding = 2) uniform sampler2D u_MetallicRoughnessTexture;
uniform bool u_UseMetallicRoughnessTexture;
layout(binding = 3) uniform sampler2D u_AOTexture;
uniform bool u_UseAOTexture;

// Emissive: light the surface gives off itself
layout(binding = 4) uniform sampler2D u_EmissiveTexture;
uniform bool u_UseEmissiveTexture;
uniform vec3 u_EmissiveFactor;   // Linear, can be brighter than 1

// Camera, lights, shadows, IBL and the BRDF (Chapter 47)
#include "pbr_lighting.glsl"

// ============================================================================
// Main Fragment Shader
// ============================================================================
void main()
{
    float alpha = TestAlpha(v_TexCoords);

    // Normalize interpolated vectors
    vec3 N = normalize(v_Normal);

    // Chapter 34: Normal Mapping — perturb normal using tangent-space map
    if (u_UseNormalMap)
    {
        vec3 normalMap = texture(u_NormalTexture, v_TexCoords).rgb;
        normalMap = normalMap * 2.0 - 1.0;  // [0,1] -> [-1,1] (tangent space)
        N = normalize(v_TBN * normalMap);    // Transform to world space via TBN
    }

    // The normal points away from the front. Seen from behind, it has to point the other way (Chapter 52b)
    if (!gl_FrontFacing)
        N = -N;

    // Get albedo from texture or uniform
    vec3 albedo = u_Albedo * v_Color;
    if (u_UseAlbedoTexture)
    {
        vec3 texColor = texture(u_AlbedoTexture, v_TexCoords).rgb;
        // sRGB decode: colour textures are stored gamma-encoded and uploaded as GL_RGBA8, and the tone-mapping pass gamma-encodes again
        albedo *= pow(texColor, vec3(2.2));
    }
    
    // Metallic-roughness: glTF packs roughness in G and metalness in B, each a multiplier on the scalar factor
    float metallic = u_Metallic;
    float roughness = u_Roughness;
    if (u_UseMetallicRoughnessTexture)
    {
        vec3 mr = texture(u_MetallicRoughnessTexture, v_TexCoords).rgb;
        roughness = max(roughness * mr.g, 0.05);  // Same floor as PBRMaterial::SetRoughness, GGX divides by zero at 0
        metallic *= mr.b;
    }
    float ao = u_AO;
    if (u_UseAOTexture)
        ao *= texture(u_AOTexture, v_TexCoords).r;

    // Emissive: the map is a color, so it is decoded like the albedo. The factor is linear already
    vec3 emissive = u_EmissiveFactor;
    if (u_UseEmissiveTexture)
        emissive *= pow(texture(u_EmissiveTexture, v_TexCoords).rgb, vec3(2.2));

    // Chapter 47: the lighting itself is shared with the deferred path
    Surface surface;
    surface.WorldPos = v_WorldPos;
    surface.Normal = N;
    surface.Albedo = albedo;
    surface.Metallic = metallic;
    surface.Roughness = roughness;
    surface.AO = ao;
    surface.Emissive = emissive;
    surface.FragPosLightSpace = v_FragPosLightSpace;
    vec3 color = ComputeLighting(surface);

    // ========================================================================
    // Output HDR Color (Chapter 39: Tone mapping moved to separate pass)
    // ========================================================================

    // Output raw linear HDR values (no tone mapping, no gamma correction)
    // These will be processed by the tone mapping shader
    // Alpha only matters while blending is on (Chapter 33: Blending & Transparency)
    FragColor = vec4(color, alpha);
}
