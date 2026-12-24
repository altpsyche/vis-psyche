// Chapter 47: PBR lighting shared by defaultlit.shader (forward) and deferred_lighting.shader.
// Moved out of defaultlit.shader. The includer brings the #version line and fills a Surface.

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
// Screen-Space Ambient Occlusion (Chapter 48)
// ============================================================================
layout(binding = 13) uniform sampler2D u_SSAOTexture;  // Same size as the screen
uniform bool u_UseSSAO;

// ============================================================================
// Screen-Space Reflections (Chapter 49)
// ============================================================================
layout(binding = 14) uniform sampler2D u_SSRTexture;  // rgb = color * a, a = confidence, blurred in the mipmaps
uniform bool u_UseSSR;

// What the screen shows in the mirror direction. Alpha 0 where the environment map must answer
vec4 SampleScreenReflection(float roughness)
{
    if (!u_UseSSR)
        return vec4(0.0);

    // A rough surface spreads the reflection over an angle that grows with roughness * roughness.
    // An angle covers more pixels on a larger screen, so the height belongs to the blur
    vec2 size = vec2(textureSize(u_SSRTexture, 0));
    float lod = log2(1.0 + 0.1 * size.y * roughness * roughness);

    // One ray per pixel says little about a very rough surface
    float fade = 1.0 - smoothstep(0.3, 0.6, roughness);
    return textureLod(u_SSRTexture, gl_FragCoord.xy / size, lod) * fade;
}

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
// flat metallic surfaces. Blends in a fallback color in two cases:
// 1. The direction points below the horizon
// 2. The environment is dark there, whatever the direction
// It can only add light: a channel where the environment is brighter stays as it is.
// ----------------------------------------------------------------------------
vec3 SampleEnvironmentWithFallback(samplerCube envMap, vec3 direction, float lod)
{
    vec3 envColor = textureLod(envMap, direction, lod).rgb;

    // Calculate luminance of the environment sample
    float envLuminance = dot(envColor, vec3(0.2126, 0.7152, 0.0722));

    // Fallback color, only where it is brighter than the environment
    vec3 fallbackColor = max(envColor, u_LowerHemisphereColor);

    // Factor 1: How much the direction points below horizon
    // direction.y < 0 means pointing below horizon
    float downFactor = max(-direction.y, 0.0);  // 0 at horizon, 1 pointing straight down
    downFactor = smoothstep(0.0, 0.5, downFactor);

    // Factor 2: How dark is the environment sample (inverse luminance)
    // This ensures even horizontal reflections into dark areas get some color
    float darknessFactor = 1.0 - smoothstep(0.0, 0.1, envLuminance);

    // Combine factors: use whichever is stronger. Above 1, mix() would overshoot
    float blendFactor = clamp(max(downFactor, darknessFactor * 0.7) * u_LowerHemisphereIntensity, 0.0, 1.0);

    return mix(envColor, fallbackColor, blendFactor);
}

vec3 SampleIrradianceWithFallback(samplerCube irrMap, vec3 normal)
{
    vec3 irrColor = texture(irrMap, normal).rgb;

    // Calculate luminance
    float irrLuminance = dot(irrColor, vec3(0.2126, 0.7152, 0.0722));

    // Fallback color (dimmer for diffuse), only where it is brighter
    vec3 fallbackColor = max(irrColor, u_LowerHemisphereColor * 0.5);

    // Factor 1: Normals pointing down
    float downFactor = max(-normal.y, 0.0);
    downFactor = smoothstep(0.0, 0.5, downFactor);

    // Factor 2: Dark irradiance samples
    float darknessFactor = 1.0 - smoothstep(0.0, 0.05, irrLuminance);

    // Combine factors
    float blendFactor = clamp(max(downFactor, darknessFactor * 0.5) * u_LowerHemisphereIntensity, 0.0, 1.0);

    return mix(irrColor, fallbackColor, blendFactor);
}

// ============================================================================
// Point Light Contribution
// Chapter 44: reads from the SSBO. Chapter 46: a function, since two loops call it
// ============================================================================
vec3 ShadePointLight(int i, vec3 worldPos, vec3 N, vec3 V, vec3 albedo, float metallic, float roughness, vec3 F0)
{
    // Light direction and distance
    vec3 lightPos = lights[i].Position.xyz;
    float dist = length(lightPos - worldPos);
    float range = lights[i].Position.w;
    if (dist >= range)
        return vec3(0.0);

    vec3 L = normalize(lightPos - worldPos);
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
// Shared entry point
// ============================================================================

// Everything the lighting needs to know about one point on a surface
struct Surface
{
    vec3 WorldPos;
    vec3 Normal;              // World space, normalized
    vec3 Albedo;              // Linear
    float Metallic;
    float Roughness;
    float AO;
    vec3 Emissive;            // Linear, added after the lighting
    vec4 FragPosLightSpace;   // For the shadow map
};

// Light leaving the surface towards the camera, in linear HDR
vec3 ComputeLighting(Surface s)
{
    vec3 N = s.Normal;
    vec3 V = normalize(u_ViewPos - s.WorldPos);
    vec3 albedo = s.Albedo;
    float metallic = s.Metallic;
    float roughness = s.Roughness;
    float ao = s.AO;

    // Chapter 48: the AO map knows the small folds of one material, SSAO knows the objects around it.
    // Both reduce only the ambient light below
    if (u_UseSSAO)
        ao *= texelFetch(u_SSAOTexture, ivec2(gl_FragCoord.xy), 0).r;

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
                Lo += ShadePointLight(i, s.WorldPos, N, V, albedo, metallic, roughness, F0);
            }
        }
    }
    else
    {
        for (int i = 0; i < u_PointLightCount; ++i)
            Lo += ShadePointLight(i, s.WorldPos, N, V, albedo, metallic, roughness, F0);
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
        float shadow = CalculateShadow(s.FragPosLightSpace, N, L);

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
        // Chapter 49: where the screen has an answer, it replaces the environment map. It is light from the
        // scene, so u_IBLIntensity does not scale it, and what the ray found needs no SSAO estimate
        vec4 screen = SampleScreenReflection(roughness);
        specularIBL *= 1.0 - screen.a;
        ambient = (kD_IBL * diffuseIBL + specularIBL) * ao * u_IBLIntensity;
        ambient += screen.rgb * (F0 * envBRDF.x + envBRDF.y) * s.AO;
    }
    else
    {
        // Fallback to simple ambient (Chapter 37 style)
        ambient = vec3(0.03) * albedo * ao;
    }

    // Emissive light needs no light source, so neither shadows nor occlusion reduce it
    vec3 color = ambient + Lo + s.Emissive;

    // Chapter 46: blue = 1 light, green = 16, red = 32 or more, black = none
    if (u_UseLightTiles && u_ShowLightHeatmap)
    {
        float t = clamp(float(tileLightCount) / 32.0, 0.0, 1.0);
        vec3 heat = t < 0.5 ? mix(vec3(0.0, 0.0, 1.0), vec3(0.0, 1.0, 0.0), t * 2.0)
                            : mix(vec3(0.0, 1.0, 0.0), vec3(1.0, 0.0, 0.0), t * 2.0 - 1.0);
        color = tileLightCount > 0 ? heat : vec3(0.0);
    }

    return color;
}
