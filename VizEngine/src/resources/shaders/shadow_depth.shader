#shader vertex
#version 460 core

layout(location = 0) in vec4 aPos;
layout(location = 3) in vec2 aTexCoords;

out vec2 v_TexCoords;

uniform mat4 u_LightSpaceMatrix;  // Light's projection * view
uniform mat4 u_Model;              // Model matrix

void main()
{
    // Transform vertex to light's clip space
    gl_Position = u_LightSpaceMatrix * u_Model * aPos;
    v_TexCoords = aTexCoords;
}


#shader fragment
#version 460 core

in vec2 v_TexCoords;

#include "alpha_test.glsl"

void main()
{
    // Depth is written automatically, but not for a discarded fragment
    TestAlpha(v_TexCoords);
}
