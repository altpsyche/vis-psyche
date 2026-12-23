#shader vertex
#version 460 core

// Match existing Mesh vertex layout (see Mesh.cpp SetupMesh)
layout(location = 0) in vec4 aPos;       // Position (vec4)
layout(location = 1) in vec3 aNormal;    // Normal (vec3)
layout(location = 2) in vec4 aColor;     // Color (vec4) - unused in PBR but must be declared
layout(location = 3) in vec2 aTexCoords; // TexCoords (vec2)
layout(location = 4) in vec3 aTangent;   // Tangent (vec3) - Chapter 34: Normal Mapping
layout(location = 5) in vec3 aBitangent; // Bitangent (vec3) - Chapter 34: Normal Mapping

out vec3 v_WorldPos;
out vec3 v_Normal;
out vec2 v_TexCoords;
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
in vec4 v_FragPosLightSpace;
in mat3 v_TBN;  // Tangent-Bitangent-Normal matrix (Chapter 34)

// ============================================================================
// Material Parameters
// ============================================================================
uniform vec3 u_Albedo;           // Base color (or tint if using texture)
uniform float u_Metallic;        // 0 = dielectric, 1 = metal
uniform float u_Roughness;       // 0 = smooth, 1 = rough
uniform float u_AO;              // Ambient occlusion
uniform float u_Alpha;           // Opacity (Chapter 33: Blending)

// Every sampler gets its own fixed texture unit (same numbers as TextureSlots in Commons.h).
// Without this they all default to unit 0, and a samplerCube and a sampler2D on one unit is a GL error at draw time.

// Albedo/Base color texture
layout(binding = 0) uniform sampler2D u_AlbedoTexture;
uniform bool u_UseAlbedoTexture;

// Normal map (Chapter 34: Normal Mapping)
layout(binding = 1) uniform sampler2D u_NormalTexture;
uniform bool u_UseNormalMap;

// glTF material maps: roughness in G and metalness in B scale u_Roughness and u_Metallic, occlusion in R scales u_AO
layout(binding = 2) uniform sampler2D u_MetallicRoughnessTexture;
uniform bool u_UseMetallicRoughnessTexture;
layout(binding = 3) uniform sampler2D u_AOTexture;
uniform bool u_UseAOTexture;

// ============================================================================
// Camera
// ============================================================================
uniform vec3 u_ViewPos;

// ============================================================================
// Lights — Chapter 44: SSBO replaces fixed uniform arrays (no 4-light cap).
//
// GPUPointLight must match the C++ GPUPointLight struct in LightManager.h.
// std430 packs vec4 at 16-byte alignment, float at 4-byte — 48 bytes total.
// ============================================================================
struct PointLight
{
    vec4 Position;   // xyz = world position, w = range (Chapter 46)
    vec4 Color;      // xyz = diffuse radiance, w unused
    float Constant;
    float Linear;
    float Quadratic;
    float _pad;
};

layout(std430, binding = 0) readonly buffer LightBuffer
{
    PointLight lights[];
};
uniform int u_PointLightCount;

// ============================================================================
// Light tiles — Chapter 46: Forward+.
// light_culling.shader writes one bit per light for every screen tile.
// ============================================================================
#define TILE_SIZE 16   // Must match ForwardPlusRenderPath::TileSize

layout(std430, binding = 1) readonly buffer LightTileBuffer
{
    uint tileMasks[];
};
uniform bool u_UseLightTiles;     // false = plain forward, loop over all lights
uniform int u_TileCountX;
uniform int u_WordsPerTile;       // 32 lights per word
uniform int u_TileListOffset;     // First word of the opaque or the transparent lists
uniform bool u_ShowLightHeatmap;  // Show the number of lights per tile

// ============================================================================
// Directional Light (optional, for unified lighting with existing scene)
// ============================================================================
uniform vec3 u_DirLightDirection;   // Direction FROM light (normalized)
uniform vec3 u_DirLightColor;       // Radiance (intensity baked in)
uniform bool u_UseDirLight;         // Enable directional light

// ============================================================================
// Shadow Mapping
// ============================================================================
layout(binding = 8) uniform sampler2D u_ShadowMap;

// ============================================================================
// Image-Based Lighting (Chapter 38)
// ============================================================================
layout(binding = 5) uniform samplerCube u_IrradianceMap;
layout(binding = 6) uniform samplerCube u_PrefilteredMap;
layout(binding = 7) uniform sampler2D u_BRDF_LUT;
uniform float u_MaxReflectionLOD;
uniform bool u_UseIBL;
uniform float u_IBLIntensity;  // Controls strength of environment lighting (default 1.0)

// Lower hemisphere fallback (prevents black reflections on flat surfaces)
uniform vec3 u_LowerHemisphereColor;  // Color for reflections pointing below horizon
uniform float u_LowerHemisphereIntensity;  // Blend intensity (0 = off, 1 = full)

// ============================================================================
// Constants
// ============================================================================
const float PI = 3.14159265359;

// ============================================================================
// Shadow Calculation (PCF)
// ============================================================================

// Calculate shadow with PCF (Percentage Closer Filtering)
// Returns 0.0 = fully lit, 1.0 = fully in shadow
float CalculateShadow(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir)
{
    // Perspective divide to get NDC coordinates
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    
    // Transform from [-1, 1] to [0, 1] range for texture sampling
    projCoords = projCoords * 0.5 + 0.5;
    
    // Outside shadow map bounds = no shadow
    if (projCoords.z > 1.0)
        return 0.0;
    if (projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;
    
    float currentDepth = projCoords.z;
    
    // Slope-scaled bias to prevent shadow acne
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.001);
    
    // PCF: Sample 3x3 kernel and average for soft shadows
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(u_ShadowMap, 0);
    
    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            vec2 offset = vec2(x, y) * texelSize;
            float closestDepth = texture(u_ShadowMap, projCoords.xy + offset).r;
            shadow += currentDepth - bias > closestDepth ? 1.0 : 0.0;
        }
    }
    
    shadow /= 9.0;
    return shadow;
}

// ============================================================================
// PBR Helper Functions
// ============================================================================

// ----------------------------------------------------------------------------
// Normal Distribution Function: GGX/Trowbridge-Reitz
// Approximates the proportion of microfacets aligned with halfway vector H.
// 
// Formula: D = α² / (π * ((n·h)²(α² - 1) + 1)²)
// Where α = roughness²
// ----------------------------------------------------------------------------
float DistributionGGX(vec3 N, vec3 H, float roughness)
{
    float a = roughness * roughness;        // α = roughness² (perceptual mapping)
    float a2 = a * a;                       // α²
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH * NdotH;
    
    float nom = a2;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    denom = PI * denom * denom;
    
    return nom / denom;
}

// ----------------------------------------------------------------------------
// Geometry Function: Schlick-GGX (single direction)
// Models self-shadowing of microfacets.
// 
// Formula: G1 = (n·v) / ((n·v)(1 - k) + k)
// Where k = (roughness + 1)² / 8 for direct lighting
// ----------------------------------------------------------------------------
float GeometrySchlickGGX(float NdotV, float roughness)
{
    float r = (roughness + 1.0);
    float k = (r * r) / 8.0;    // k for direct lighting
    
    float nom = NdotV;
    float denom = NdotV * (1.0 - k) + k;
    
    return nom / denom;
}

// ----------------------------------------------------------------------------
// Geometry Function: Smith (combined shadowing and masking)
// Combines view and light direction geometry terms.
// 
// Formula: G = G1(n, v) * G1(n, l)
// ----------------------------------------------------------------------------
float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness)
{
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    float ggx2 = GeometrySchlickGGX(NdotV, roughness);  // View direction (masking)
    float ggx1 = GeometrySchlickGGX(NdotL, roughness);  // Light direction (shadowing)
    
    return ggx1 * ggx2;
}

// ----------------------------------------------------------------------------
// Fresnel Equation: Schlick Approximation
// Models how reflectivity increases at grazing angles.
// 
// Formula: F = F0 + (1 - F0)(1 - cosθ)^5
// Where F0 = reflectance at normal incidence
// ----------------------------------------------------------------------------
vec3 FresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Fresnel-Schlick with roughness for IBL (accounts for rough surfaces)
vec3 FresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness)
{
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// ----------------------------------------------------------------------------
// Environment Reflection Fallback
// Provides a minimum reflection floor to prevent pure black reflections on
// flat metallic surfaces. Works in two ways:
// 1. Blends in fallback color for downward-facing reflections (below horizon)
// 2. Adds minimum ambient to ALL dark reflections (prevents black regardless of direction)
// ----------------------------------------------------------------------------
vec3 SampleEnvironmentWithFallback(samplerCube envMap, vec3 direction, float lod)
{
    vec3 envColor = textureLod(envMap, direction, lod).rgb;

    // Calculate luminance of the environment sample
    float envLuminance = dot(envColor, vec3(0.2126, 0.7152, 0.0722));

    // Fallback color (what we blend in when environment is dark)
    vec3 fallbackColor = u_LowerHemisphereColor;

    // Factor 1: How much the direction points below horizon
    // direction.y < 0 means pointing below horizon
    float downFactor = max(-direction.y, 0.0);  // 0 at horizon, 1 pointing straight down
    downFactor = smoothstep(0.0, 0.5, downFactor);

    // Factor 2: How dark is the environment sample (inverse luminance)
    // This ensures even horizontal reflections into dark areas get some color
    float darknessFactor = 1.0 - smoothstep(0.0, 0.1, envLuminance);

    // Combine factors: use whichever is stronger
    float blendFactor = max(downFactor, darknessFactor * 0.7) * u_LowerHemisphereIntensity;

    return mix(envColor, fallbackColor, blendFactor);
}

vec3 SampleIrradianceWithFallback(samplerCube irrMap, vec3 normal)
{
    vec3 irrColor = texture(irrMap, normal).rgb;

    // Calculate luminance
    float irrLuminance = dot(irrColor, vec3(0.2126, 0.7152, 0.0722));

    // Fallback color (dimmer for diffuse)
    vec3 fallbackColor = u_LowerHemisphereColor * 0.5;

    // Factor 1: Normals pointing down
    float downFactor = max(-normal.y, 0.0);
    downFactor = smoothstep(0.0, 0.5, downFactor);

    // Factor 2: Dark irradiance samples
    float darknessFactor = 1.0 - smoothstep(0.0, 0.05, irrLuminance);

    // Combine factors
    float blendFactor = max(downFactor, darknessFactor * 0.5) * u_LowerHemisphereIntensity;

    return mix(irrColor, fallbackColor, blendFactor);
}

// ============================================================================
// Point Light Contribution
// Chapter 44: reads from the SSBO. Chapter 46: a function, since two loops call it
// ============================================================================
vec3 ShadePointLight(int i, vec3 N, vec3 V, vec3 albedo, float metallic, float roughness, vec3 F0)
{
    // Light direction and distance
    vec3 lightPos = lights[i].Position.xyz;
    float dist = length(lightPos - v_WorldPos);
    float range = lights[i].Position.w;
    if (dist >= range)
        return vec3(0.0);

    vec3 L = normalize(lightPos - v_WorldPos);
    vec3 H = normalize(V + L);  // Halfway vector

    // Attenuation — tri-factor model (Chapter 17) replaces inverse-square.
    // 1 / (Kc + Kl*d + Kq*d²) gives artist-controllable falloff.
    float attenuation = 1.0 / (lights[i].Constant
                              + lights[i].Linear    * dist
                              + lights[i].Quadratic * dist * dist);

    // Chapter 46: the tri-factor model never reaches zero. Fade it out smoothly up to the range,
    // so a tile that leaves the light out looks the same as one that includes it
    float fade = 1.0 - pow(dist / range, 4.0);
    attenuation *= fade * fade;
    vec3 radiance = lights[i].Color.xyz * attenuation;

    // ====================================================================
    // Cook-Torrance BRDF
    // ====================================================================

    // D: Normal Distribution Function (microfacet alignment)
    float D = DistributionGGX(N, H, roughness);

    // F: Fresnel (angle-dependent reflectivity)
    float cosTheta = max(dot(H, V), 0.0);
    vec3 F = FresnelSchlick(cosTheta, F0);

    // G: Geometry (self-shadowing/masking)
    float G = GeometrySmith(N, V, L, roughness);

    // Specular BRDF: (D * F * G) / (4 * NdotV * NdotL)
    vec3 numerator = D * F * G;
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    float denominator = 4.0 * NdotV * NdotL + 0.0001;  // Avoid divide by zero
    vec3 specular = numerator / denominator;

    // ====================================================================
    // Diffuse Component (Lambertian)
    // ====================================================================

    // kS = Fresnel (specular contribution)
    // kD = 1 - kS (diffuse contribution, energy conservation)
    vec3 kS = F;
    vec3 kD = vec3(1.0) - kS;

    // Metals have no diffuse (all energy goes to specular)
    kD *= (1.0 - metallic);

    // Lambertian diffuse: albedo / π
    vec3 diffuse = kD * albedo / PI;

    // ====================================================================
    // Combine and Accumulate
    // ====================================================================
    return (diffuse + specular) * radiance * NdotL;
}

// ============================================================================
// Main Fragment Shader
// ============================================================================
void main()
{
    // Normalize interpolated vectors
    vec3 N = normalize(v_Normal);

    // Chapter 34: Normal Mapping — perturb normal using tangent-space map
    if (u_UseNormalMap)
    {
        vec3 normalMap = texture(u_NormalTexture, v_TexCoords).rgb;
        normalMap = normalMap * 2.0 - 1.0;  // [0,1] -> [-1,1] (tangent space)
        N = normalize(v_TBN * normalMap);    // Transform to world space via TBN
    }

    vec3 V = normalize(u_ViewPos - v_WorldPos);

    // Get albedo from texture or uniform
    vec3 albedo = u_Albedo;
    if (u_UseAlbedoTexture)
    {
        vec4 texColor = texture(u_AlbedoTexture, v_TexCoords);
        // sRGB decode: colour textures are stored gamma-encoded and uploaded as GL_RGBA8, and the tone-mapping pass gamma-encodes again
        albedo = pow(texColor.rgb, vec3(2.2)) * u_Albedo;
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

    // Calculate F0 (base reflectivity)
    // Dielectrics: 0.04 (approximately 4% reflectivity)
    // Metals: use albedo as F0 (tinted reflections)
    vec3 F0 = vec3(0.04);
    F0 = mix(F0, albedo, metallic);
    
    // Accumulate radiance from all lights
    vec3 Lo = vec3(0.0);
    
    // Chapter 46: with Forward+ only the lights of our tile, otherwise all of them
    int tileLightCount = 0;
    if (u_UseLightTiles)
    {
        ivec2 tile = ivec2(gl_FragCoord.xy) / TILE_SIZE;
        int firstWord = u_TileListOffset + (tile.y * u_TileCountX + tile.x) * u_WordsPerTile;

        for (int word = 0; word < u_WordsPerTile; ++word)
        {
            uint mask = tileMasks[firstWord + word];
            tileLightCount += bitCount(mask);

            // Visit the set bits from low to high, clearing each one
            while (mask != 0u)
            {
                int i = word * 32 + findLSB(mask);
                mask &= mask - 1u;
                Lo += ShadePointLight(i, N, V, albedo, metallic, roughness, F0);
            }
        }
    }
    else
    {
        for (int i = 0; i < u_PointLightCount; ++i)
            Lo += ShadePointLight(i, N, V, albedo, metallic, roughness, F0);
    }

    // ========================================================================
    // Directional Light Contribution (if enabled)
    // ========================================================================
    if (u_UseDirLight)
    {
        // Direction TO light (negate the uniform which is FROM light)
        vec3 L = normalize(-u_DirLightDirection);
        vec3 H = normalize(V + L);
        
        // No attenuation for directional lights (infinitely far)
        vec3 radiance = u_DirLightColor;
        
        // Cook-Torrance BRDF (same as point lights)
        float D = DistributionGGX(N, H, roughness);
        float cosTheta = max(dot(H, V), 0.0);
        vec3 F = FresnelSchlick(cosTheta, F0);
        float G = GeometrySmith(N, V, L, roughness);
        
        vec3 numerator = D * F * G;
        float NdotV = max(dot(N, V), 0.0);
        float NdotL = max(dot(N, L), 0.0);
        float denominator = 4.0 * NdotV * NdotL + 0.0001;
        vec3 specular = numerator / denominator;
        
        vec3 kS = F;
        vec3 kD = (vec3(1.0) - kS) * (1.0 - metallic);
        vec3 diffuse = kD * albedo / PI;
        
        // Calculate shadow for directional light
        float shadow = CalculateShadow(v_FragPosLightSpace, N, L);
        
        // Apply shadow to directional light contribution
        Lo += (1.0 - shadow) * (diffuse + specular) * radiance * NdotL;
    }
    
    // ========================================================================
    // Ambient Lighting (IBL or fallback)
    // ========================================================================
    vec3 ambient;
    
    if (u_UseIBL)
    {
        // ----- Diffuse IBL -----
        // Use Fresnel with roughness for IBL to account for surface roughness
        vec3 kS_IBL = FresnelSchlickRoughness(max(dot(N, V), 0.0), F0, roughness);
        vec3 kD_IBL = (vec3(1.0) - kS_IBL) * (1.0 - metallic);

        // Sample irradiance with lower hemisphere fallback
        vec3 irradiance = SampleIrradianceWithFallback(u_IrradianceMap, N);
        vec3 diffuseIBL = irradiance * albedo;

        // ----- Specular IBL -----
        vec3 R = reflect(-V, N);

        // Sample pre-filtered environment
        float mipLevel = roughness * u_MaxReflectionLOD;
        vec3 prefilteredColor = SampleEnvironmentWithFallback(u_PrefilteredMap, R, mipLevel);

        // Look up BRDF integration
        vec2 envBRDF = texture(u_BRDF_LUT, vec2(max(dot(N, V), 0.0), roughness)).rg;

        // Reconstruct specular: F0 * scale + bias
        vec3 specularIBL = prefilteredColor * (F0 * envBRDF.x + envBRDF.y);

        // ----- Minimum Metallic Reflection Floor -----
        // For highly metallic surfaces, ensure a minimum reflection based on the fallback color
        // This prevents pure black even when environment and BRDF combine to near-zero
        float metallicFactor = metallic * (1.0 - roughness);  // Strongest for shiny metals
        vec3 minReflection = u_LowerHemisphereColor * F0 * metallicFactor * u_LowerHemisphereIntensity;
        specularIBL = max(specularIBL, minReflection);

        // ----- Combine -----
        ambient = (kD_IBL * diffuseIBL + specularIBL) * ao * u_IBLIntensity;
    }
    else
    {
        // Fallback to simple ambient (Chapter 37 style)
        ambient = vec3(0.03) * albedo * ao;
    }
    
    vec3 color = ambient + Lo;

    // Chapter 46: blue = 1 light, green = 16, red = 32 or more, black = none
    if (u_UseLightTiles && u_ShowLightHeatmap)
    {
        float t = clamp(float(tileLightCount) / 32.0, 0.0, 1.0);
        vec3 heat = t < 0.5 ? mix(vec3(0.0, 0.0, 1.0), vec3(0.0, 1.0, 0.0), t * 2.0)
                            : mix(vec3(0.0, 1.0, 0.0), vec3(1.0, 0.0, 0.0), t * 2.0 - 1.0);
        color = tileLightCount > 0 ? heat : vec3(0.0);
    }
    
    // ========================================================================
    // Output HDR Color (Chapter 39: Tone mapping moved to separate pass)
    // ========================================================================

    // Output raw linear HDR values (no tone mapping, no gamma correction)
    // These will be processed by the tone mapping shader
    // Alpha from u_Alpha uniform (Chapter 33: Blending & Transparency)
    FragColor = vec4(color, u_Alpha);
}
