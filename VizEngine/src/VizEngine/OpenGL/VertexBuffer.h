// VizEngine/src/VizEngine/OpenGL/VertexBuffer.h
// Chapter 9: Buffer Classes — OpenGL VBO (Vertex Buffer Object) RAII wrapper.

#pragma once

#include <cstddef>
#include <glad/glad.h>
#include "VizEngine/Core.h"

namespace VizEngine
{
	class VizEngine_API VertexBuffer
	{
	public:
		// Constructor that generates a Vertex Buffer Object and links it to vertices
		VertexBuffer(const void* vertices, size_t size);
		~VertexBuffer();

		// Prevent copying (Rule of 5)
		VertexBuffer(const VertexBuffer&) = delete;
		VertexBuffer& operator=(const VertexBuffer&) = delete;

		// Allow moving
		VertexBuffer(VertexBuffer&& other) noexcept;
		VertexBuffer& operator=(VertexBuffer&& other) noexcept;

		// Binds the VertexBuffer
		void Bind() const;
		// Unbinds the VertexBuffer
		void Unbind() const;

		// Getter for ID
		inline unsigned int GetID() const { return m_vbo; }

	private:
		unsigned int m_vbo;
	};
}