#shader vertex
#version 460 core

// Chapter 44: shadow_depth.shader for instanced draws
layout(location = 0) in vec4 aPos;

// Per-instance model matrix, same locations as instanced.shader (Chapter 35)
layout(location = 6) in vec4 aInstanceModel0;
layout(location = 7) in vec4 aInstanceModel1;
layout(location = 8) in vec4 aInstanceModel2;
layout(location = 9) in vec4 aInstanceModel3;

uniform mat4 u_LightSpaceMatrix;  // Light's projection * view

void main()
{
    mat4 instanceModel = mat4(
        aInstanceModel0,
        aInstanceModel1,
        aInstanceModel2,
        aInstanceModel3
    );

    gl_Position = u_LightSpaceMatrix * instanceModel * aPos;
}


#shader fragment
#version 460 core

void main()
{
    // Depth is written automatically, no color output needed
}
