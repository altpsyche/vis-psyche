#shader vertex
#version 460 core

// Chapter 71b: a grid on the ground, without any lines in a buffer
layout(location = 0) in vec3 aPos;

out vec2 v_Place;

void main()
{
    v_Place = aPos.xy;
    gl_Position = vec4(aPos, 1.0);
}


#shader fragment
#version 460 core

out vec4 FragColor;

in vec2 v_Place;  // From -1 to 1

layout(binding = 12) uniform sampler2D u_DepthTexture;

uniform mat4 u_ViewProjection;
uniform mat4 u_InvViewProjection;
uniform vec3 u_Eye;
uniform vec4 u_Color;
uniform float u_Step;
uniform float u_LinesPerStep;
uniform float u_Height;
uniform float u_Distance;

// 1 on a line, 0 one pixel away from it. The size of a pixel is in meters
float Lines(vec2 ground, vec2 pixel, float step)
{
    vec2 away = abs(fract(ground / step - 0.5) - 0.5) * step / pixel;
    return 1.0 - min(min(away.x, away.y), 1.0);
}

void main()
{
    // Where does the ray through this pixel hit the ground?
    vec4 end = u_InvViewProjection * vec4(v_Place, 1.0, 1.0);
    vec3 direction = normalize(end.xyz / end.w - u_Eye);
    float above = u_Eye.y - u_Height;
    float along = -above / direction.y;
    vec2 ground = u_Eye.xz + along * direction.xz;
    vec2 pixel = max(fwidth(ground), 1e-6);  // Before the first discard, because it needs the neighbors
    if (direction.y == 0.0 || along <= 0.0)
        discard;  // The sky

    // A bit closer to the eye, so that it is in front of a floor at the same height (Chapter 61)
    vec4 clip = u_ViewProjection * vec4(u_Eye + 0.995 * along * direction, 1.0);
    if (clip.w <= 0.0 || clip.z < -clip.w)
        discard;  // In front of the near plane
    float depth = min(clip.z / clip.w * 0.5 + 0.5, 1.0);
    if (depth > texelFetch(u_DepthTexture, ivec2(gl_FragCoord.xy), 0).r)
        discard;

    // Lines need some pixels between them. If the step is too small for that, the next one takes over
    float level = max(0.0, log(max(pixel.x, pixel.y) * 10.0 / u_Step) / log(u_LinesPerStep));
    float step = u_Step * pow(u_LinesPerStep, floor(level));
    float fade = fract(level);
    float strength = 0.5 * (1.0 - fade) * Lines(ground, pixel, step);
    step *= u_LinesPerStep;
    strength = max(strength, mix(1.0, 0.5, fade) * Lines(ground, pixel, step));
    step *= u_LinesPerStep;
    strength = max(strength, Lines(ground, pixel, step));

    // The axes, X in red and Z in blue
    vec3 color = u_Color.rgb;
    vec2 axes = 1.0 - min(abs(ground) / (1.5 * pixel), 1.0);
    if (max(axes.x, axes.y) > 0.0)
    {
        color = axes.y > axes.x ? vec3(0.9, 0.25, 0.25) : vec3(0.3, 0.45, 1.0);
        strength = max(strength, 2.0 * max(axes.x, axes.y));
    }

    // It fades away before the horizon, where all lines are in one pixel
    float reach = max(u_Distance, 10.0 * abs(above));
    strength *= 1.0 - smoothstep(0.3 * reach, reach, length(ground - u_Eye.xz));
    FragColor = vec4(color, min(u_Color.a * strength, 1.0));
}
