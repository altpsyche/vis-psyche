#shader vertex
#version 460 core

// Chapter 71: draws numbers instead of colors, for clicks in the viewport and for the outline
layout(location = 0) in vec4 aPos;
layout(location = 3) in vec2 aTexCoords;

out vec2 v_TexCoords;

uniform mat4 u_Model;
uniform mat4 u_View;
uniform mat4 u_Projection;

// The outline compares our depth with the one of the scene, see depth_normal.shader
invariant gl_Position;

void main()
{
    vec4 worldPos = u_Model * aPos;
    v_TexCoords = aTexCoords;
    gl_Position = u_Projection * u_View * vec4(worldPos.xyz, 1.0);
}


#shader fragment
#version 460 core

in vec2 v_TexCoords;

#include "alpha_test.glsl"
#include "entity_id.glsl"

void main()
{
    TestAlpha(v_TexCoords);  // A click between the leaves goes through
    WriteNumber();
}
