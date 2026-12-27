// VizEngine/src/VizEngine/OpenGL/VertexBuffer.cpp

#include "VertexBuffer.h"
#include "VizEngine/Log.h"
#include <glad/glad.h>

namespace VizEngine
{
    VertexBuffer::VertexBuffer(const void* data, size_t size)
    {
        glGenBuffers(1, &m_vbo);
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
        glBufferData(GL_ARRAY_BUFFER, size, data, GL_STATIC_DRAW);
        VP_CORE_TRACE("VertexBuffer created: ID={}", m_vbo);
    }

    VertexBuffer::~VertexBuffer()
    {
        if (m_vbo != 0)
        {
            glDeleteBuffers(1, &m_vbo);
            VP_CORE_TRACE("VertexBuffer deleted: ID={}", m_vbo);
        }
    }

    VertexBuffer::VertexBuffer(VertexBuffer&& other) noexcept
        : m_vbo(other.m_vbo)
    {
        other.m_vbo = 0;
    }

    VertexBuffer& VertexBuffer::operator=(VertexBuffer&& other) noexcept
    {
        if (this != &other)
        {
            if (m_vbo != 0)
                glDeleteBuffers(1, &m_vbo);
            m_vbo = other.m_vbo;
            other.m_vbo = 0;
        }
        return *this;
    }

    void VertexBuffer::Bind() const
    {
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    }

    void VertexBuffer::Unbind() const
    {
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

}  // namespace VizEngine
