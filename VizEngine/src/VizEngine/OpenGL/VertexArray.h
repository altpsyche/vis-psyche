// VizEngine/src/VizEngine/OpenGL/VertexArray.h
// Chapter 9: Buffer Classes — OpenGL VAO (Vertex Array Object) with attribute linking.
// Chapter 35: Instancing — LinkInstanceBuffer for per-instance attribute divisors.

#pragma once

#include "VizEngine/Core.h"
#include "VertexBuffer.h"
#include "VertexBufferLayout.h"

namespace VizEngine
{
    class VizEngine_API VertexArray
    {
    public:
        VertexArray();
        ~VertexArray();

        // No copying
        VertexArray(const VertexArray&) = delete;
        VertexArray& operator=(const VertexArray&) = delete;

        // Allow moving
        VertexArray(VertexArray&& other) noexcept;
        VertexArray& operator=(VertexArray&& other) noexcept;

        void Bind() const;
        void Unbind() const;

        void LinkVertexBuffer(const VertexBuffer& vb, const VertexBufferLayout& layout) const;

        // Chapter 35: Links a per-instance VBO with glVertexAttribDivisor
        void LinkInstanceBuffer(const VertexBuffer& instanceBuffer, const VertexBufferLayout& layout,
                                unsigned int startAttribIndex) const;

        unsigned int GetID() const { return m_vao; }

    private:
        unsigned int m_vao = 0;
    };

}  // namespace VizEngine
