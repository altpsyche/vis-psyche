#shader vertex
#version 460 core

// Chapter 32: Simple solid-color shader for stencil outlines
layout(location = 0) in vec4 aPos;
layout(location = 3) in vec2 aTexCoords;

out vec2 v_TexCoords;

uniform mat4 u_Model;
uniform mat4 u_View;
uniform mat4 u_Projection;

void main()
{
    gl_Position = u_Projection * u_View * u_Model * aPos;
    v_TexCoords = aTexCoords;
}


#shader fragment
#version 460 core

out vec4 FragColor;

in vec2 v_TexCoords;

uniform vec4 u_OutlineColor;

#include "alpha_test.glsl"

void main()
{
    TestAlpha(v_TexCoords);  // The outline of a leaf, not of the card it is painted on (Chapter 42c)
    FragColor = u_OutlineColor;
}
