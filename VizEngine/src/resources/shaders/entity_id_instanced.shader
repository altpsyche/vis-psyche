#shader vertex
#version 460 core

// Chapter 71: entity_id.shader for instanced draws
layout(location = 0) in vec4 aPos;

// Per-instance model matrix, same locations as instanced.shader (Chapter 35)
layout(location = 6) in vec4 aInstanceModel0;
layout(location = 7) in vec4 aInstanceModel1;
layout(location = 8) in vec4 aInstanceModel2;
layout(location = 9) in vec4 aInstanceModel3;

uniform mat4 u_View;
uniform mat4 u_Projection;

// Keep the position math identical to instanced.shader
invariant gl_Position;

void main()
{
    mat4 instanceModel = mat4(
        aInstanceModel0,
        aInstanceModel1,
        aInstanceModel2,
        aInstanceModel3
    );
    vec4 worldPos = instanceModel * aPos;
    gl_Position = u_Projection * u_View * worldPos;
}


#shader fragment
#version 460 core

#include "entity_id.glsl"

void main()
{
    WriteNumber();  // One number for all instances, because they are one entity
}
