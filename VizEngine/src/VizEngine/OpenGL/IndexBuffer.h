// VizEngine/src/VizEngine/OpenGL/IndexBuffer.h
// Chapter 9: Buffer Classes — OpenGL IBO/EBO (Index Buffer Object) RAII wrapper.

#pragma once

#include "VizEngine/Core.h"

namespace VizEngine
{
    class VizEngine_API IndexBuffer
    {
    public:
        IndexBuffer(const unsigned int* data, unsigned int count);
        ~IndexBuffer();

        // No copying
        IndexBuffer(const IndexBuffer&) = delete;
        IndexBuffer& operator=(const IndexBuffer&) = delete;

        // Allow moving
        IndexBuffer(IndexBuffer&& other) noexcept;
        IndexBuffer& operator=(IndexBuffer&& other) noexcept;

        void Bind() const;
        void Unbind() const;

        unsigned int GetCount() const { return m_Count; }
        unsigned int GetID() const { return m_ibo; }

    private:
        unsigned int m_ibo = 0;
        unsigned int m_Count = 0;
    };

}  // namespace VizEngine
