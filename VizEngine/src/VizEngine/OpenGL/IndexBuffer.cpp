// VizEngine/src/VizEngine/OpenGL/IndexBuffer.cpp

#include "IndexBuffer.h"
#include "VizEngine/Log.h"
#include <glad/glad.h>

namespace VizEngine
{
    IndexBuffer::IndexBuffer(const unsigned int* data, unsigned int count)
        : m_Count(count)
    {
        glGenBuffers(1, &m_ibo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, count * sizeof(unsigned int), data, GL_STATIC_DRAW);
        VP_CORE_TRACE("IndexBuffer created: ID={}, Count={}", m_ibo, m_Count);
    }

    IndexBuffer::~IndexBuffer()
    {
        if (m_ibo != 0)
        {
            glDeleteBuffers(1, &m_ibo);
            VP_CORE_TRACE("IndexBuffer deleted: ID={}", m_ibo);
        }
    }

    IndexBuffer::IndexBuffer(IndexBuffer&& other) noexcept
        : m_ibo(other.m_ibo), m_Count(other.m_Count)
    {
        other.m_ibo = 0;
        other.m_Count = 0;
    }

    IndexBuffer& IndexBuffer::operator=(IndexBuffer&& other) noexcept
    {
        if (this != &other)
        {
            if (m_ibo != 0)
                glDeleteBuffers(1, &m_ibo);
            m_ibo = other.m_ibo;
            m_Count = other.m_Count;
            other.m_ibo = 0;
            other.m_Count = 0;
        }
        return *this;
    }

    void IndexBuffer::Bind() const
    {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
    }

    void IndexBuffer::Unbind() const
    {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }

}  // namespace VizEngine
