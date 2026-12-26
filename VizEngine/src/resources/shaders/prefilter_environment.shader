#shader vertex
#version 460 core

layout(location = 0) in vec3 aPos;

out vec3 v_WorldPos;

uniform mat4 u_Projection;
uniform mat4 u_View;

void main()
{
    v_WorldPos = aPos;
    gl_Position = u_Projection * u_View * vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out vec4 FragColor;

in vec3 v_WorldPos;

uniform samplerCube u_EnvironmentMap;
uniform float u_Roughness;

// Fewer samples need a smaller picture for a rough surface, or they show as dots (Chapter 58c)
uniform int u_SampleCount = 1024;
uniform float u_LevelAtFullRoughness = 0.0;  // Mip level

const float PI = 3.14159265359;

// ----------------------------------------------------------------------------
// Van der Corput radical inverse (bit manipulation for low-discrepancy)
// ----------------------------------------------------------------------------
float RadicalInverse_VdC(uint bits) 
{
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return float(bits) * 2.3283064365386963e-10; // 1 / 2^32
}

// ----------------------------------------------------------------------------
// Hammersley low-discrepancy sequence
// Produces well-distributed 2D points for importance sampling
// ----------------------------------------------------------------------------
vec2 Hammersley(uint i, uint N)
{
    return vec2(float(i) / float(N), RadicalInverse_VdC(i));
}

// ----------------------------------------------------------------------------
// GGX Importance Sampling
// Generates sample directions biased toward GGX lobe
// ----------------------------------------------------------------------------
vec3 ImportanceSampleGGX(vec2 Xi, vec3 N, float roughness)
{
    float a = roughness * roughness;
    
    // Convert 2D sample to spherical coordinates using GGX distribution
    float phi = 2.0 * PI * Xi.x;
    float cosTheta = sqrt((1.0 - Xi.y) / (1.0 + (a*a - 1.0) * Xi.y));
    float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
    
    // Spherical to Cartesian (tangent space, Z-up)
    vec3 H;
    H.x = cos(phi) * sinTheta;
    H.y = sin(phi) * sinTheta;
    H.z = cosTheta;
    
    // Transform from tangent space to world space
    vec3 up = abs(N.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 tangent = normalize(cross(up, N));
    vec3 bitangent = cross(N, tangent);
    
    vec3 sampleVec = tangent * H.x + bitangent * H.y + N * H.z;
    return normalize(sampleVec);
}

// ----------------------------------------------------------------------------
// Main: Convolve environment with GGX for this roughness level
// ----------------------------------------------------------------------------
void main()
{
    vec3 N = normalize(v_WorldPos);
    
    // Assumption: view direction = reflection direction = normal
    // This is the "isotropic" simplification from Karis
    vec3 R = N;
    vec3 V = R;
    
    vec3 prefilteredColor = vec3(0.0);
    float totalWeight = 0.0;
    
    uint sampleCount = uint(u_SampleCount);
    for (uint i = 0u; i < sampleCount; ++i)
    {
        vec2 Xi = Hammersley(i, sampleCount);
        vec3 H = ImportanceSampleGGX(Xi, N, u_Roughness);
        vec3 L = normalize(2.0 * dot(V, H) * H - V);
        
        float NdotL = max(dot(N, L), 0.0);
        if (NdotL > 0.0)
        {
            // Sample environment at reflected direction
            // A fixed mip level: texture() would pick a blurry mip where the basis turns quickly
            prefilteredColor += textureLod(u_EnvironmentMap, L, u_Roughness * u_LevelAtFullRoughness).rgb * NdotL;
            totalWeight += NdotL;
        }
    }
    
    prefilteredColor = prefilteredColor / totalWeight;
    
    FragColor = vec4(prefilteredColor, 1.0);
}
