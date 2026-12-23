#shader vertex
#version 460 core

// Chapter 47: G-buffer pass for instanced objects
layout(location = 0) in vec4 aPos;
layout(location = 1) in vec3 aNormal;

// Per-instance model matrix, same locations as instanced.shader (Chapter 35)
layout(location = 6) in vec4 aInstanceModel0;
layout(location = 7) in vec4 aInstanceModel1;
layout(location = 8) in vec4 aInstanceModel2;
layout(location = 9) in vec4 aInstanceModel3;

out vec3 v_Normal;

uniform mat4 u_View;
uniform mat4 u_Projection;

// Keep the position math identical to instanced.shader, their forward pass compares depths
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

    // Same normal as instanced.shader (sufficient for uniform scaling)
    v_Normal = normalize(mat3(instanceModel) * aNormal);

    gl_Position = u_Projection * u_View * worldPos;
}


#shader fragment
#version 460 core

// Same layout as gbuffer.shader
layout(location = 0) out vec4 AlbedoOut;
layout(location = 1) out vec4 NormalOut;
layout(location = 2) out vec4 MaterialOut;
layout(location = 3) out vec4 EmissiveOut;

in vec3 v_Normal;

void main()
{
    // Instanced objects have a lighting model of their own (instanced.shader), so they are drawn forward
    // after the lighting pass. Here they only leave their depth and normal: alpha 0 means "do not light"
    AlbedoOut = vec4(0.0);
    NormalOut = vec4(normalize(v_Normal), 1.0);
    MaterialOut = vec4(0.0);
    EmissiveOut = vec4(0.0);
}
