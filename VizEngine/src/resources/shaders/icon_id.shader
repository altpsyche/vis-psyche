#shader vertex
#version 460 core

#include "icon.glsl"


#shader fragment
#version 460 core

in vec2 v_TexCoords;

layout(binding = 13) uniform sampler2D u_Image;

#include "entity_id.glsl"

void main()
{
    if (texture(u_Image, v_TexCoords).r < 0.3)
        discard;  // Outside of the border
    WriteNumber();
}
