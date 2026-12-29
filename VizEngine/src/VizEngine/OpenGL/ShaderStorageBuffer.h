// VizEngine/src/VizEngine/OpenGL/ShaderStorageBuffer.h
// Chapter 44: Light Management & SSBOs — RAII wrapper for GL_SHADER_STORAGE_BUFFER.
// Mirrors VertexBuffer (Chapter 9): construct, SetData, Bind to a binding point, destroy.
// Chapter 46: Forward+ Rendering — Reserve added for buffers that a shader fills.
// Chapter 71: Selecting in the Viewport — Read added.

#pragma once

#include "VizEngine/Core.h"
#include <cstddef>

namespace VizEngine
{
    /**
     * ShaderStorageBuffer wraps a GL_SHADER_STORAGE_BUFFER (SSBO).
     *
     * SSBOs (OpenGL 4.3+) are like uniform buffers but:
     *   - Readable AND writable from shaders
     *   - Much larger capacity (at least 128 MB guaranteed)
     *   - Support variable-length arrays (`[]` in GLSL)
     *
     * Usage:
     *   ShaderStorageBuffer ssbo;
     *   ssbo.SetData(data.data(), data.size() * sizeof(T));  // upload
     *   ssbo.Bind(0);  // bind to binding point 0 → layout(binding=0) in shader
     */
    class VizEngine_API ShaderStorageBuffer
    {
    public:
        ShaderStorageBuffer();
        ~ShaderStorageBuffer();

        // Prevent copying — one buffer, one owner.
        ShaderStorageBuffer(const ShaderStorageBuffer&) = delete;
        ShaderStorageBuffer& operator=(const ShaderStorageBuffer&) = delete;

        // Allow moving.
        ShaderStorageBuffer(ShaderStorageBuffer&& other) noexcept;
        ShaderStorageBuffer& operator=(ShaderStorageBuffer&& other) noexcept;

        /**
         * Upload data to the GPU.
         * If size <= previously allocated size, uses glBufferSubData (no reallocation).
         * Otherwise reallocates with glBufferData and GL_DYNAMIC_DRAW.
         */
        void SetData(const void* data, size_t size);

        /**
         * Make room for at least `size` bytes without uploading anything (Chapter 46).
         * For buffers that a compute shader fills. The contents are undefined after growing.
         */
        void Reserve(size_t size);

        /**
         * Copy the contents back into the program (Chapter 71). Waits until the GPU has written them.
         */
        void Read(void* data, size_t size, size_t offset = 0) const;

        /**
         * Bind this SSBO to a numbered binding point.
         * Must match `layout(std430, binding = N)` in the GLSL shader.
         */
        void Bind(unsigned int bindingPoint) const;

        void Unbind(unsigned int bindingPoint) const;

        unsigned int GetID() const { return m_ssbo; }

    private:
        unsigned int m_ssbo = 0;
        size_t       m_allocatedSize = 0;
    };
}
