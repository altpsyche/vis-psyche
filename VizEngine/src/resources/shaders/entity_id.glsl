// Chapter 71: the end of both entity_id shaders

layout(location = 0) out uint NumberOut;

uniform int u_Number;
uniform bool u_ListAll;  // Everything that is drawn at a pixel, also what is behind something else

// Must match the size in SelectionPass.cpp
const uint MaxHits = 1024u;

layout(std430, binding = 2) buffer HitBuffer
{
    uint count;
    uint unused;
    uvec2 hits[];  // Number and depth, in no order
};

void WriteNumber()
{
    if (u_ListAll)
    {
        // Many fragments run at the same time. Each one gets a place of its own
        uint place = atomicAdd(count, 1u);
        if (place < MaxHits)
            hits[place] = uvec2(uint(u_Number), floatBitsToUint(gl_FragCoord.z));
    }
    NumberOut = uint(u_Number);
}
