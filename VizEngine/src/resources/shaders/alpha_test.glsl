// Chapter 52b: the opacity of a surface, for every pass that must agree on its shape

layout(binding = 0) uniform sampler2D u_AlbedoTexture;  // Its alpha channel is the opacity
uniform bool u_UseAlbedoTexture;
uniform float u_Alpha;           // Opacity of the whole object (Chapter 33: Blending)
uniform float u_AlphaCutoff;     // Below this there is no surface. 0 = keep everything

float TestAlpha(vec2 texCoords)
{
    float alpha = u_Alpha;
    if (u_UseAlbedoTexture)
        alpha *= texture(u_AlbedoTexture, texCoords).a;

    if (alpha < u_AlphaCutoff)
        discard;
    return alpha;
}
