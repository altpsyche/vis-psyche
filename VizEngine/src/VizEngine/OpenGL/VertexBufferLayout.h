// VizEngine/src/VizEngine/OpenGL/VertexBufferLayout.h
// Chapter 9: Buffer Classes — typed vertex attribute layout descriptor (stride + element list).

#pragma once

#include "VizEngine/Core.h"
#include <vector>
#include <glad/glad.h>

namespace VizEngine
{
    struct VertexBufferElement
    {
        unsigned int type;
        unsigned int count;
        unsigned char normalised;

        static unsigned int GetSizeOfType(unsigned int type)
        {
            switch (type)
            {
                case GL_FLOAT: return sizeof(float);
            }
            return 0;
        }
    };

    class VizEngine_API VertexBufferLayout
    {
    public:
        VertexBufferLayout() : m_Stride(0) {}

        template<typename T>
        void Push(unsigned int count);

        const std::vector<VertexBufferElement>& GetElements() const { return m_Elements; }
        unsigned int GetStride() const { return m_Stride; }

    private:
        std::vector<VertexBufferElement> m_Elements;
        unsigned int m_Stride;
    };

    // Template specialization for float, the only type our vertices use
    template<>
    inline void VertexBufferLayout::Push<float>(unsigned int count)
    {
        m_Elements.push_back({ GL_FLOAT, count, GL_FALSE });
        m_Stride += count * sizeof(float);
    }

}  // namespace VizEngine
