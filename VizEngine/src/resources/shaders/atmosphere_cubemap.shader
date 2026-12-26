#shader vertex
#version 460 core

// Chapter 58c: the sky as a cubemap, for image-based lighting.
// The sun is not in it, because the directional light has its light already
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

#include "atmosphere.glsl"

void main()
{
    vec3 direction = normalize(v_WorldPos);
    bool isSky = asin(direction.y) > HORIZON;
    FragColor = vec4(texture(u_SkyTable, SkyUV(direction, isSky)).rgb, 1.0);
}
