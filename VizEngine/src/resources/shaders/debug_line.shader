#shader vertex
#version 460 core

// Chapter 61: turns each line of DebugDraw into two triangles that are some pixels wide

// Must match DebugLine in LineList.h
struct Line
{
    vec4 From;
    vec4 To;
    vec4 Color;
};

layout(std430, binding = 2) readonly buffer LineBuffer
{
    Line lines[];
};

uniform int u_First;    // Where the list begins in the buffer (Chapter 71b)
uniform mat4 u_View;
uniform mat4 u_Projection;
uniform vec2 u_ScreenSize;
uniform float u_Width;  // In pixels

out vec4 v_Color;
out float v_Across;     // Distance from the middle of the line, in pixels
flat out float v_HalfWidth;

vec4 ToClipSpace(vec4 world)
{
    // A bit closer to the eye, so that a line on a surface is in front of it.
    // Scaling around the eye does not move the point on the screen
    vec3 view = (u_View * world).xyz * 0.995;
    return u_Projection * vec4(view, 1.0);
}

void main()
{
    Line line = lines[u_First + gl_InstanceID];
    vec4 from = ToClipSpace(line.From);
    vec4 to = ToClipSpace(line.To);

    // Cut off what is behind the near plane, where z + w < 0. Behind the eye, w is negative,
    // and the division below would put the point on the wrong side of the screen
    float fromDistance = from.z + from.w;
    float toDistance = to.z + to.w;
    if (fromDistance < 0.0 && toDistance < 0.0)
    {
        gl_Position = vec4(2.0, 2.0, 0.0, 1.0);  // Outside of the screen
        return;
    }
    if (fromDistance < 0.0)
        from = mix(from, to, fromDistance / (fromDistance - toDistance));
    if (toDistance < 0.0)
        to = mix(to, from, toDistance / (toDistance - fromDistance));

    // Divide here and not later. Then everything below, and v_Across too, is linear on the screen
    from.xyz /= from.w;
    to.xyz /= to.w;

    // A line that points at the eye has no direction on the screen. It becomes a dot
    vec2 pixels = (to.xy - from.xy) * 0.5 * u_ScreenSize;
    float len = length(pixels);
    vec2 along = len > 0.01 ? pixels / len : vec2(1.0, 0.0);
    vec2 across = vec2(-along.y, along.x);

    // Corners 0 and 1 are at the start, 2 and 3 at the end. Half a pixel more on each side for the soft edge
    float end = gl_VertexID < 2 ? -1.0 : 1.0;
    float side = gl_VertexID % 2 == 0 ? -1.0 : 1.0;
    v_HalfWidth = 0.5 * u_Width + 0.5;
    v_Across = side * v_HalfWidth;
    v_Color = line.Color;

    // Half a width longer at both ends, so that the corners of a box are closed
    vec3 point = end < 0.0 ? from.xyz : to.xyz;
    vec2 offset = along * end * 0.5 * u_Width + across * v_Across;
    gl_Position = vec4(point.xy + offset * 2.0 / u_ScreenSize, point.z, 1.0);
}

#shader fragment
#version 460 core

out vec4 FragColor;

in vec4 v_Color;
in float v_Across;
flat in float v_HalfWidth;

layout(binding = 12) uniform sampler2D u_DepthTexture;

uniform float u_HiddenOpacity;

void main()
{
    float opacity = clamp(v_HalfWidth - abs(v_Across), 0.0, 1.0);

    // Behind the far plane, z is above 1. The sky has the depth 1, and nothing is behind the sky
    float depth = min(gl_FragCoord.z, 1.0);
    if (depth > texelFetch(u_DepthTexture, ivec2(gl_FragCoord.xy), 0).r)
        opacity *= u_HiddenOpacity;

    FragColor = vec4(v_Color.rgb, v_Color.a * opacity);
}
