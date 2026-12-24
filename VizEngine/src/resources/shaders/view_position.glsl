// Chapter 48: view-space position and normal of a pixel, for screen-space effects.
// Included by ssao.shader, ssao_blur.shader and ssr.shader (Chapter 49). The includer brings the #version line.

layout(binding = 1) uniform sampler2D u_NormalTexture;   // World space, w = 0 for the background
layout(binding = 12) uniform sampler2D u_DepthTexture;

uniform mat4 u_View;
uniform mat4 u_InvProjection;

// The camera is at the origin and looks along -z, so a larger z is closer to the camera
vec3 ViewPosition(vec2 uv)
{
    float depth = texture(u_DepthTexture, uv).r;
    vec4 position = u_InvProjection * vec4(vec3(uv, depth) * 2.0 - 1.0, 1.0);
    return position.xyz / position.w;
}
