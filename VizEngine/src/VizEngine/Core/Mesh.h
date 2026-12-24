// VizEngine/src/VizEngine/Core/Mesh.h
// Chapter 13: Transform and Mesh — Vertex struct, Mesh class, factory shapes (Pyramid, Cube, Plane).
// Chapter 34: Normal Mapping — Tangent and Bitangent added to Vertex for TBN matrix, CreateSphere added.
// Chapter 43: Scene Renderer — constructor for raw vertex data and SetupMesh added.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include "VizEngine/OpenGL/VertexArray.h"
#include "VizEngine/OpenGL/VertexBuffer.h"
#include "VizEngine/OpenGL/IndexBuffer.h"
#include "VizEngine/OpenGL/VertexBufferLayout.h"
#include <vector>
#include <memory>

namespace VizEngine
{
	// Vertex structure with position, normal, color, texture coordinates, and tangent frame
	struct Vertex
	{
		glm::vec4 Position;
		glm::vec3 Normal;
		glm::vec4 Color;
		glm::vec2 TexCoords;
		glm::vec3 Tangent = glm::vec3(0.0f);    // Tangent vector for normal mapping (Chapter 34)
		glm::vec3 Bitangent = glm::vec3(0.0f);  // Bitangent vector for normal mapping (Chapter 34)

		Vertex() = default;

		// Constructor with normal
		Vertex(const glm::vec4& pos, const glm::vec3& norm, const glm::vec4& col, const glm::vec2& tex)
			: Position(pos), Normal(norm), Color(col), TexCoords(tex) {}

		// Convenience: vec3 position (w defaults to 1)
		Vertex(const glm::vec3& pos, const glm::vec3& norm, const glm::vec4& col, const glm::vec2& tex)
			: Position(glm::vec4(pos, 1.0f)), Normal(norm), Color(col), TexCoords(tex) {}

		// Legacy constructor (defaults normal to up)
		Vertex(const glm::vec4& pos, const glm::vec4& col, const glm::vec2& tex)
			: Position(pos), Normal(0.0f, 1.0f, 0.0f), Color(col), TexCoords(tex) {}
	};

	class VizEngine_API Mesh
	{
	public:
		Mesh(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
		Mesh(const float* vertexData, size_t vertexDataSize, const unsigned int* indices, size_t indexCount);
		~Mesh() = default;

		// Prevent copying
		Mesh(const Mesh&) = delete;
		Mesh& operator=(const Mesh&) = delete;

		// Allow moving
		Mesh(Mesh&& other) noexcept = default;
		Mesh& operator=(Mesh&& other) noexcept = default;

		void Bind() const;
		void Unbind() const;

		unsigned int GetIndexCount() const { return m_IndexBuffer->GetCount(); }
		const VertexArray& GetVertexArray() const { return *m_VertexArray; }
		const IndexBuffer& GetIndexBuffer() const { return *m_IndexBuffer; }

		// Factory methods for common shapes
		static std::unique_ptr<Mesh> CreatePyramid();
		static std::unique_ptr<Mesh> CreateCube();
		static std::unique_ptr<Mesh> CreatePlane(float size = 1.0f, float uvRepeat = 1.0f);
		static std::unique_ptr<Mesh> CreateSphere(float radius = 1.0f, int segments = 32);

	private:
		void SetupMesh(const float* vertexData, size_t vertexDataSize, const unsigned int* indices, size_t indexCount);

		std::unique_ptr<VertexArray> m_VertexArray;
		std::unique_ptr<VertexBuffer> m_VertexBuffer;
		std::unique_ptr<IndexBuffer> m_IndexBuffer;
	};
}

