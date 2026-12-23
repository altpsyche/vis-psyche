#shader compute
#version 460 core

// Chapter 46: tile-based light culling for Forward+.
// One work group handles one screen tile, one invocation handles one pixel of it.
// TILE_SIZE must match ForwardPlusRenderPath::TileSize and defaultlit.shader.
#define TILE_SIZE 16
layout(local_size_x = TILE_SIZE, local_size_y = TILE_SIZE) in;

// Same layout as GPUPointLight in LightManager.h
struct PointLight
{
    vec4 Position;   // xyz = world position, w = range
    vec4 Color;
    float Constant;
    float Linear;
    float Quadratic;
    float _pad;
};

layout(std430, binding = 0) readonly buffer LightBuffer
{
    PointLight lights[];
};

// One bit per light. Every tile owns u_WordsPerTile words in each of two lists:
// first the lists for opaque objects of all tiles, then the lists for transparent objects.
layout(std430, binding = 1) writeonly buffer LightTileBuffer
{
    uint tileMasks[];
};

layout(binding = 12) uniform sampler2D u_DepthTexture;

uniform mat4 u_View;
uniform mat4 u_Projection;
uniform mat4 u_InvProjection;
uniform int u_PointLightCount;
uniform int u_WordsPerTile;
uniform int u_TransparentOffset;   // First word of the lists for transparent objects

// Shared by the invocations of one work group. Depth is never negative, and for such floats
// the bit patterns sort like the values, so the integer atomics find the right minimum and maximum
shared uint s_MinDepth;
shared uint s_MaxDepth;

// Positive distance in front of the camera for a depth buffer value
float LinearDepth(float depth)
{
    return u_Projection[3][2] / (depth * 2.0 - 1.0 + u_Projection[2][2]);
}

// View-space point on the far plane behind a pixel corner
vec3 FarPoint(vec2 pixel, vec2 screenSize)
{
    vec4 p = u_InvProjection * vec4(pixel / screenSize * 2.0 - 1.0, 1.0, 1.0);
    return p.xyz / p.w;
}

void main()
{
    ivec2 screenSize = textureSize(u_DepthTexture, 0);
    ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);

    // ------------------------------------------------------------------------
    // 1. Depth range of the tile
    // ------------------------------------------------------------------------
    if (gl_LocalInvocationIndex == 0u)
    {
        s_MinDepth = floatBitsToUint(1.0);
        s_MaxDepth = 0u;
    }
    barrier();

    // The last row and column of tiles can reach past the screen
    if (all(lessThan(pixel, screenSize)))
    {
        float depth = texelFetch(u_DepthTexture, pixel, 0).r;
        // The background needs no light
        if (depth < 1.0)
        {
            atomicMin(s_MinDepth, floatBitsToUint(depth));
            atomicMax(s_MaxDepth, floatBitsToUint(depth));
        }
        else
        {
            // Glass can hang in front of it, though: mark the tile as open to the far plane.
            // 2.0 is larger than any depth
            atomicMax(s_MaxDepth, floatBitsToUint(2.0));
        }
    }
    barrier();

    float minDepth = uintBitsToFloat(s_MinDepth);
    float maxDepth = min(uintBitsToFloat(s_MaxDepth), 1.0);
    bool hasOpaque = minDepth < 1.0;

    float nearZ = LinearDepth(0.0);
    float minZ = LinearDepth(minDepth);
    float maxZ = LinearDepth(maxDepth);

    // ------------------------------------------------------------------------
    // 2. Side planes of the tile. They all pass through the camera, so a normal is enough
    // ------------------------------------------------------------------------
    vec2 tileMin = vec2(gl_WorkGroupID.xy) * float(TILE_SIZE);
    vec2 tileMax = tileMin + float(TILE_SIZE);
    vec2 size = vec2(screenSize);

    vec3 bottomLeft  = FarPoint(tileMin, size);
    vec3 bottomRight = FarPoint(vec2(tileMax.x, tileMin.y), size);
    vec3 topLeft     = FarPoint(vec2(tileMin.x, tileMax.y), size);
    vec3 topRight    = FarPoint(tileMax, size);

    // Normals point into the tile
    vec3 planes[4] = vec3[4](
        normalize(cross(bottomLeft, topLeft)),       // left
        normalize(cross(topRight, bottomRight)),     // right
        normalize(cross(bottomRight, bottomLeft)),   // bottom
        normalize(cross(topLeft, topRight))          // top
    );

    // ------------------------------------------------------------------------
    // 3. Test the lights. One invocation fills whole words, so no two write to the same one
    // ------------------------------------------------------------------------
    int tileIndex = int(gl_WorkGroupID.y * gl_NumWorkGroups.x + gl_WorkGroupID.x);
    int groupSize = TILE_SIZE * TILE_SIZE;

    for (int word = int(gl_LocalInvocationIndex); word < u_WordsPerTile; word += groupSize)
    {
        uint opaqueMask = 0u;
        uint transparentMask = 0u;

        int first = word * 32;
        int last = min(first + 32, u_PointLightCount);
        for (int i = first; i < last; ++i)
        {
            vec3 center = (u_View * vec4(lights[i].Position.xyz, 1.0)).xyz;
            float range = lights[i].Position.w;

            bool inside = true;
            for (int p = 0; p < 4; ++p)
                inside = inside && dot(planes[p], center) >= -range;

            // The camera looks along -Z
            float z = -center.z;
            inside = inside && z - range <= maxZ;
            if (!inside)
                continue;

            uint bit = 1u << uint(i - first);

            // Transparent objects are not in the depth buffer: they can be anywhere from the
            // near plane to the farthest opaque surface
            if (z + range >= nearZ)
                transparentMask |= bit;
            if (hasOpaque && z + range >= minZ)
                opaqueMask |= bit;
        }

        int index = tileIndex * u_WordsPerTile + word;
        tileMasks[index] = opaqueMask;
        tileMasks[u_TransparentOffset + index] = transparentMask;
    }
}
