// VizEngine/src/VizEngine/OpenGL/VertexArray.cpp

#include "VertexArray.h"
#include "VizEngine/Log.h"
#include <glad/glad.h>

namespace VizEngine
{
    VertexArray::VertexArray()
    {
        glGenVertexArrays(1, &m_vao);
        VP_CORE_TRACE("VertexArray created: ID={}", m_vao);
    }

    VertexArray::~VertexArray()
    {
        if (m_vao != 0)
        {
            glDeleteVertexArrays(1, &m_vao);
            VP_CORE_TRACE("VertexArray deleted: ID={}", m_vao);
        }
    }

    VertexArray::VertexArray(VertexArray&& other) noexcept
        : m_vao(other.m_vao)
    {
        other.m_vao = 0;
    }

    VertexArray& VertexArray::operator=(VertexArray&& other) noexcept
    {
        if (this != &other)
        {
            if (m_vao != 0)
                glDeleteVertexArrays(1, &m_vao);
            m_vao = other.m_vao;
            other.m_vao = 0;
        }
        return *this;
    }

    void VertexArray::Bind() const
    {
        glBindVertexArray(m_vao);
    }

    void VertexArray::Unbind() const
    {
        glBindVertexArray(0);
    }

    void VertexArray::LinkVertexBuffer(const VertexBuffer& vb, const VertexBufferLayout& layout) const
    {
        Bind();
        vb.Bind();

        const auto& elements = layout.GetElements();
        size_t offset = 0;

        for (unsigned int i = 0; i < elements.size(); i++)
        {
            const auto& element = elements[i];
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(
                i,
                element.count,
                element.type,
                element.normalised,
                layout.GetStride(),
                reinterpret_cast<const void*>(offset)
            );
            offset += element.count * VertexBufferElement::GetSizeOfType(element.type);
        }
    }

    // Chapter 35: Links a per-instance VBO with glVertexAttribDivisor
    void VertexArray::LinkInstanceBuffer(const VertexBuffer& instanceBuffer,
                                          const VertexBufferLayout& layout,
                                          unsigned int startAttribIndex) const
    {
        Bind();
        instanceBuffer.Bind();
        const auto& elements = layout.GetElements();
        unsigned int offset = 0;
        for (unsigned int i = 0; i < elements.size(); i++)
        {
            unsigned int attribIndex = startAttribIndex + i;
            const auto& element = elements[i];
            glEnableVertexAttribArray(attribIndex);
            glVertexAttribPointer(attribIndex, element.count, element.type, element.normalised,
                                  layout.GetStride(), reinterpret_cast<const void*>(static_cast<size_t>(offset)));
            glVertexAttribDivisor(attribIndex, 1);  // Advance once per instance
            offset += element.count * VertexBufferElement::GetSizeOfType(element.type);
        }
    }

}  // namespace VizEngine
