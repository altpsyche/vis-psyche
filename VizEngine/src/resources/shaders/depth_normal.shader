#shader vertex
#version 460 core

// Chapter 45: writes the depth and the world-space normal of opaque objects before the main pass
layout(location = 0) in vec4 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 3) in vec2 aTexCoords;
layout(location = 4) in vec3 aTangent;
layout(location = 5) in vec3 aBitangent;

out vec3 v_Normal;
out vec2 v_TexCoords;
out mat3 v_TBN;

uniform mat4 u_Model;
uniform mat3 u_NormalMatrix;
uniform mat4 u_View;
uniform mat4 u_Projection;

// The main pass compares its depth with ours, so both must compute the same position bit for bit.
// Keep the position math identical to defaultlit.shader
invariant gl_Position;

void main()
{
    vec4 worldPos = u_Model * aPos;

    v_Normal = u_NormalMatrix * aNormal;
    v_TexCoords = aTexCoords;

    // Same TBN as defaultlit.shader (Chapter 34)
    vec3 T = normalize(mat3(u_Model) * aTangent);
    vec3 B = normalize(mat3(u_Model) * aBitangent);
    vec3 N = normalize(u_NormalMatrix * aNormal);
    v_TBN = mat3(T, B, N);

    gl_Position = u_Projection * u_View * vec4(worldPos.xyz, 1.0);
}


#shader fragment
#version 460 core

// xyz = world-space normal in [-1, 1], w = 1 where an object was drawn (0 = background)
out vec4 NormalOut;

in vec3 v_Normal;
in vec2 v_TexCoords;
in mat3 v_TBN;

// Same texture unit as TextureSlots::Normal in Commons.h
layout(binding = 1) uniform sampler2D u_NormalTexture;
uniform bool u_UseNormalMap;

#include "alpha_test.glsl"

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

    NormalOut = vec4(N, 1.0);
}
