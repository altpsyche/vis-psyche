#shader vertex
#version 460 core

// Fullscreen quad (NDC coordinates)
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aTexCoords;

out vec2 v_TexCoords;

void main()
{
    v_TexCoords = aTexCoords;
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out vec4 FragColor;

in vec2 v_TexCoords;

// ============================================================================
// Uniforms
// ============================================================================
// Fixed texture units (same numbers as TextureSlots in Commons.h), so an unused sampler never shares unit 0
layout(binding = 9) uniform sampler2D u_HDRBuffer;
uniform int u_ToneMappingMode;  // 0=Reinhard, 1=ReinhardExt, 2=Exposure, 3=ACES, 4=Uncharted2
uniform float u_Exposure;       // For exposure-based and manual control
uniform float u_Gamma;          // Typically 2.2
uniform float u_WhitePoint;     // For Reinhard Extended

// Bloom (Chapter 40)
layout(binding = 10) uniform sampler2D u_BloomTexture;
uniform float u_BloomIntensity;
uniform bool u_EnableBloom;

// Color Grading (Chapter 41)
layout(binding = 11) uniform sampler3D u_ColorGradingLUT;
uniform bool u_EnableColorGrading;
uniform float u_LUTContribution;  // Blend factor (0=off, 1=full)

// Parametric color controls
uniform float u_Saturation;
uniform float u_Contrast;
uniform float u_Brightness;

// ============================================================================
// Tone Mapping Functions
// ============================================================================

// ----------------------------------------------------------------------------
// 1. Reinhard (Simple)
// ----------------------------------------------------------------------------
vec3 ReinhardToneMapping(vec3 color)
{
    return color / (color + vec3(1.0));
}

// ----------------------------------------------------------------------------
// 2. Reinhard Extended (White Point Control)
// ----------------------------------------------------------------------------
vec3 ReinhardExtendedToneMapping(vec3 color, float whitePoint)
{
    vec3 numerator = color * (1.0 + (color / (whitePoint * whitePoint)));
    return numerator / (1.0 + color);
}

// ----------------------------------------------------------------------------
// 3. Exposure-Based (Photographer's)
// ----------------------------------------------------------------------------
vec3 ExposureToneMapping(vec3 color, float exposure)
{
    return vec3(1.0) - exp(-color * exposure);
}

// ----------------------------------------------------------------------------
// 4. ACES Filmic (Stephen Hill Fitted Curve)
// More accurate than Narkowicz, with proper color space transforms
// ----------------------------------------------------------------------------

// sRGB => XYZ => D65_2_D60 => AP1 => RRT_SAT
const mat3 ACESInputMat = mat3(
    0.59719, 0.07600, 0.02840,
    0.35458, 0.90834, 0.13383,
    0.04823, 0.01566, 0.83777
);

// ODT_SAT => XYZ => D60_2_D65 => sRGB
const mat3 ACESOutputMat = mat3(
     1.60475, -0.10208, -0.00327,
    -0.53108,  1.10813, -0.07276,
    -0.07367, -0.00605,  1.07602
);

vec3 RRTAndODTFit(vec3 v)
{
    vec3 a = v * (v + 0.0245786) - 0.000090537;
    vec3 b = v * (0.983729 * v + 0.4329510) + 0.238081;
    return a / b;
}

vec3 ACESFilmic(vec3 color)
{
    color = ACESInputMat * color;
    color = RRTAndODTFit(color);
    color = ACESOutputMat * color;
    return clamp(color, 0.0, 1.0);
}

// ----------------------------------------------------------------------------
// 5. Uncharted 2 (Hable)
// Complex shoulder function with excellent highlight preservation
// ----------------------------------------------------------------------------
vec3 Uncharted2ToneMapping(vec3 color)
{
    float A = 0.15;  // Shoulder strength
    float B = 0.50;  // Linear strength
    float C = 0.10;  // Linear angle
    float D = 0.20;  // Toe strength
    float E = 0.02;  // Toe numerator
    float F = 0.30;  // Toe denominator
    float W = 11.2;  // Linear white point
    
    // Apply curve to color
    vec3 curr = ((color * (A * color + C * B) + D * E) / 
                 (color * (A * color + B) + D * F)) - E / F;
    
    // Apply curve to white point
    float white = ((W * (A * W + C * B) + D * E) / 
                   (W * (A * W + B) + D * F)) - E / F;
    
    return curr / white;
}

// ============================================================================
// Parametric Color Grading
// ============================================================================

vec3 ApplyParametricGrading(vec3 color)
{
    // Saturation
    vec3 grayscale = vec3(dot(color, vec3(0.2126, 0.7152, 0.0722)));
    color = mix(grayscale, color, u_Saturation);
    
    // Contrast
    color = (color - 0.5) * u_Contrast + 0.5;
    
    // Brightness
    color = color + u_Brightness;
    
    // Clamp to valid range
    color = clamp(color, 0.0, 1.0);
    
    return color;
}

// ============================================================================
// Main Fragment Shader
// ============================================================================
void main()
{
    // Sample HDR color from framebuffer
    vec3 hdrColor = texture(u_HDRBuffer, v_TexCoords).rgb;
    
    // ========================================================================
    // Bloom Composite (BEFORE tone mapping, in HDR space)
    // ========================================================================
    if (u_EnableBloom)
    {
        vec3 bloomColor = texture(u_BloomTexture, v_TexCoords).rgb;
        hdrColor += bloomColor * u_BloomIntensity;
    }
    
    // Apply exposure (for all modes except Reinhard simple)
    vec3 exposedColor = hdrColor * u_Exposure;
    
    // Apply tone mapping based on selected mode
    vec3 ldrColor;
    
    if (u_ToneMappingMode == 0)
    {
        // Reinhard (simple, no exposure)
        ldrColor = ReinhardToneMapping(hdrColor);
    }
    else if (u_ToneMappingMode == 1)
    {
        // Reinhard Extended (with white point)
        ldrColor = ReinhardExtendedToneMapping(exposedColor, u_WhitePoint);
    }
    else if (u_ToneMappingMode == 2)
    {
        // Exposure-based
        ldrColor = ExposureToneMapping(hdrColor, u_Exposure);
    }
    else if (u_ToneMappingMode == 3)
    {
        // ACES Filmic (recommended)
        ldrColor = ACESFilmic(exposedColor);
    }
    else if (u_ToneMappingMode == 4)
    {
        // Uncharted 2
        ldrColor = Uncharted2ToneMapping(exposedColor);
    }
    else
    {
        // Fallback: no tone mapping (for debugging)
        ldrColor = clamp(exposedColor, 0.0, 1.0);
    }
    
    // ========================================================================
    // Color Grading (AFTER tone mapping, in LDR space [0,1])
    // ========================================================================
    
    // Apply parametric grading first
    ldrColor = ApplyParametricGrading(ldrColor);
    
    // Apply LUT grading (if enabled)
    if (u_EnableColorGrading)
    {
        // Color 0 and 1 are stored at the centers of the first and last texels, not at the texture edges
        vec3 lutSize = vec3(textureSize(u_ColorGradingLUT, 0));
        vec3 lutCoord = (ldrColor * (lutSize - 1.0) + 0.5) / lutSize;
        vec3 lutColor = texture(u_ColorGradingLUT, lutCoord).rgb;
        ldrColor = mix(ldrColor, lutColor, u_LUTContribution);
    }
    
    // Apply gamma correction (linear -> sRGB)
    vec3 srgbColor = pow(ldrColor, vec3(1.0 / u_Gamma));

    // The display has only 256 steps, which shows as bands in a dark sky. Noise of half a step
    // up or down hides them (Chapter 58c)
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    srgbColor += (noise - 0.5) / 255.0;
    
    FragColor = vec4(srgbColor, 1.0);
}
