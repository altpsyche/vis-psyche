// Chapter 71b: the vertex shader of both icon shaders

// Must match ViewIcon in IconPass.h
struct Icon
{
    vec3 Position;
    uint Entity;
    vec4 Color;
    vec4 Area;
};

layout(std430, binding = 3) readonly buffer IconBuffer
{
    Icon icons[];
};

uniform int u_First;  // Where the list begins in the buffer
uniform mat4 u_View;
uniform mat4 u_Projection;
uniform vec2 u_ScreenSize;
uniform float u_Size;  // In pixels

out vec2 v_TexCoords;
flat out vec4 v_Color;

void main()
{
    Icon icon = icons[u_First + gl_InstanceID];
    vec3 view = (u_View * vec4(icon.Position, 1.0)).xyz;

    // An icon right in front of the eye would only be in the way
    float distance = -view.z;
    float opacity = smoothstep(0.5, 1.0, distance);
    v_Color = vec4(icon.Color.rgb, icon.Color.a * opacity);
    if (opacity < 0.1)
    {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);  // Outside of the screen
        return;
    }

    // It counts as a ball, and we see its front. Otherwise a lamp would hide the icon of the light in it.
    // Moving it towards the eye changes the depth, but not the place on the screen
    float radius = max(0.3, u_Size * distance / (u_ScreenSize.y * u_Projection[1][1]));
    vec4 clip = u_Projection * vec4(view * max(1.0 - radius / distance, 0.1), 1.0);

    // Corner 0 is at the bottom left, 1 at the bottom right, 2 at the top left. In the image, v goes down
    vec2 corner = vec2(gl_VertexID % 2, gl_VertexID / 2);
    v_TexCoords = mix(icon.Area.xw, icon.Area.zy, corner);
    clip.xy += (2.0 * corner - 1.0) * u_Size / u_ScreenSize * clip.w;
    gl_Position = clip;
}
