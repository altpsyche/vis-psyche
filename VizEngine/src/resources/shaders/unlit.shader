#shader vertex
#version 460 core

layout (location = 0) in vec4 aPos;       // Position (w=1)
layout (location = 1) in vec3 aNormal;    // Normal (unused in unlit)
layout (location = 2) in vec4 aColor;     // Vertex color
layout (location = 3) in vec2 aTexCoord;  // Texture coords (used in Chapter 11)

out vec4 v_Color;
out vec2 v_TexCoord;

uniform mat4 u_MVP;

void main()
{
    gl_Position = u_MVP * aPos;
    v_Color = aColor;
    v_TexCoord = aTexCoord;
}

#shader fragment
#version 460 core

in vec4 v_Color;
in vec2 v_TexCoord;
out vec4 FragColor;

uniform vec4 u_ObjectColor;
uniform sampler2D u_MainTex;
uniform bool u_UseTexture;

void main()
{
    // Sample texture and multiply with vertex color and object color. White stands for "no texture"
    vec4 texColor = u_UseTexture ? texture(u_MainTex, v_TexCoord) : vec4(1.0);
    vec3 combinedColor = v_Color.rgb * u_ObjectColor.rgb * texColor.rgb;
    FragColor = vec4(combinedColor, texColor.a * u_ObjectColor.a);
}
