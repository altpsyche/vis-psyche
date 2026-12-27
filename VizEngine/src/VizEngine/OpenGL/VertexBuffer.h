// VizEngine/src/VizEngine/OpenGL/VertexBuffer.h
// Chapter 9: Buffer Classes — OpenGL VBO (Vertex Buffer Object) RAII wrapper.

#pragma once

#include <cstddef>
#include "VizEngine/Core.h"

namespace VizEngine
{
    class VizEngine_API VertexBuffer
    {
    public:
        VertexBuffer(const void* data, size_t size);
        ~VertexBuffer();

        // No copying
        VertexBuffer(const VertexBuffer&) = delete;
        VertexBuffer& operator=(const VertexBuffer&) = delete;

        // Allow moving
        VertexBuffer(VertexBuffer&& other) noexcept;
        VertexBuffer& operator=(VertexBuffer&& other) noexcept;

        void Bind() const;
        void Unbind() const;

        unsigned int GetID() const { return m_vbo; }

    private:
        unsigned int m_vbo = 0;
    };

}  // namespace VizEngine
