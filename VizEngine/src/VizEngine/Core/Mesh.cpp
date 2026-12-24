#include "Mesh.h"
#include <cmath>

namespace VizEngine
{
	// =========================================================================
	// Tangent Computation (Chapter 34: Normal Mapping)
	// =========================================================================
	// Computes tangent and bitangent vectors for each vertex from triangle
	// geometry and UV coordinates. Uses the standard edge/deltaUV method
	// with per-vertex accumulation and Gram-Schmidt orthogonalization.
	static void ComputeTangents(std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
	{
		// Zero out tangents/bitangents for accumulation
		for (auto& v : vertices)
		{
			v.Tangent = glm::vec3(0.0f);
			v.Bitangent = glm::vec3(0.0f);
		}

		// Process each triangle
		for (size_t i = 0; i + 2 < indices.size(); i += 3)
		{
			Vertex& v0 = vertices[indices[i + 0]];
			Vertex& v1 = vertices[indices[i + 1]];
			Vertex& v2 = vertices[indices[i + 2]];

			glm::vec3 edge1 = glm::vec3(v1.Position) - glm::vec3(v0.Position);
			glm::vec3 edge2 = glm::vec3(v2.Position) - glm::vec3(v0.Position);

			glm::vec2 deltaUV1 = v1.TexCoords - v0.TexCoords;
			glm::vec2 deltaUV2 = v2.TexCoords - v0.TexCoords;

			float det = deltaUV1.x * deltaUV2.y - deltaUV2.x * deltaUV1.y;
			if (std::abs(det) < 1e-8f)
				continue;  // Degenerate UV triangle, skip

			float invDet = 1.0f / det;

			glm::vec3 tangent;
			tangent.x = invDet * (deltaUV2.y * edge1.x - deltaUV1.y * edge2.x);
			tangent.y = invDet * (deltaUV2.y * edge1.y - deltaUV1.y * edge2.y);
			tangent.z = invDet * (deltaUV2.y * edge1.z - deltaUV1.y * edge2.z);

			glm::vec3 bitangent;
			bitangent.x = invDet * (-deltaUV2.x * edge1.x + deltaUV1.x * edge2.x);
			bitangent.y = invDet * (-deltaUV2.x * edge1.y + deltaUV1.x * edge2.y);
			bitangent.z = invDet * (-deltaUV2.x * edge1.z + deltaUV1.x * edge2.z);

			// Accumulate per-vertex (shared vertices get averaged)
			v0.Tangent += tangent;
			v1.Tangent += tangent;
			v2.Tangent += tangent;

			v0.Bitangent += bitangent;
			v1.Bitangent += bitangent;
			v2.Bitangent += bitangent;
		}

		// Normalize and orthogonalize (Gram-Schmidt)
		for (auto& v : vertices)
		{
			const glm::vec3& n = v.Normal;
			glm::vec3& t = v.Tangent;

			if (glm::length(t) < 1e-6f)
			{
				// Fallback: generate tangent from normal
				if (std::abs(n.x) < 0.9f)
					t = glm::normalize(glm::cross(n, glm::vec3(1.0f, 0.0f, 0.0f)));
				else
					t = glm::normalize(glm::cross(n, glm::vec3(0.0f, 1.0f, 0.0f)));
			}

			// Gram-Schmidt: make tangent perpendicular to normal
			t = glm::normalize(t - n * glm::dot(n, t));

			// Compute bitangent from cross product (ensures orthogonal frame)
			// The accumulated bitangent tells if the UV mapping is mirrored
			glm::vec3 b = glm::cross(n, t);
			float handedness = glm::dot(b, v.Bitangent) < 0.0f ? -1.0f : 1.0f;
			v.Bitangent = b * handedness;
		}
	}

	Mesh::Mesh(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
	{
		SetupMesh(
			reinterpret_cast<const float*>(vertices.data()),
			vertices.size() * sizeof(Vertex),
			indices.data(),
			indices.size()
		);
	}

	Mesh::Mesh(const float* vertexData, size_t vertexDataSize, const unsigned int* indices, size_t indexCount)
	{
		SetupMesh(vertexData, vertexDataSize, indices, indexCount);
	}

	void Mesh::SetupMesh(const float* vertexData, size_t vertexDataSize, const unsigned int* indices, size_t indexCount)
	{
		m_VertexArray = std::make_unique<VertexArray>();
		m_VertexBuffer = std::make_unique<VertexBuffer>(vertexData, vertexDataSize);

		VertexBufferLayout layout;
		layout.Push<float>(4); // Position (vec4)
		layout.Push<float>(3); // Normal (vec3)
		layout.Push<float>(4); // Color (vec4)
		layout.Push<float>(2); // TexCoords (vec2)
		layout.Push<float>(3); // Tangent (vec3)   - Chapter 34: Normal Mapping
		layout.Push<float>(3); // Bitangent (vec3) - Chapter 34: Normal Mapping

		m_VertexArray->LinkVertexBuffer(*m_VertexBuffer, layout);

		// The index buffer comes last, because the bound VAO remembers it.
		// Created earlier, it would replace the index buffer of another mesh's VAO
		m_IndexBuffer = std::make_unique<IndexBuffer>(indices, static_cast<unsigned int>(indexCount));
	}

	void Mesh::Bind() const
	{
		m_VertexArray->Bind();
		m_IndexBuffer->Bind();
	}

	void Mesh::Unbind() const
	{
		m_VertexArray->Unbind();
		m_IndexBuffer->Unbind();
	}

	std::unique_ptr<Mesh> Mesh::CreatePyramid()
	{
		// For proper lighting, each face needs its own vertices with correct normals
		glm::vec4 white(1.0f, 1.0f, 1.0f, 1.0f);
		
		// Calculate face normals for the 4 side faces
		// Side face normals point outward at an angle
		float sideAngle = glm::atan(0.8f, 0.5f); // Height / half-base
		float ny = glm::sin(glm::radians(90.0f) - sideAngle);
		float nxz = glm::cos(glm::radians(90.0f) - sideAngle);
		
		glm::vec3 normFront(0.0f, ny, nxz);         // Front face (+Z)
		glm::vec3 normBack(0.0f, ny, -nxz);         // Back face (-Z)
		glm::vec3 normLeft(-nxz, ny, 0.0f);         // Left face (-X)
		glm::vec3 normRight(nxz, ny, 0.0f);         // Right face (+X)
		glm::vec3 normDown(0.0f, -1.0f, 0.0f);      // Base (down)

		std::vector<Vertex> vertices = {
			// Base (facing down) - 4 vertices
			Vertex(glm::vec4(-0.5f, 0.0f,  0.5f, 1.0f), normDown, white, glm::vec2(0.0f, 1.0f)),  // 0
			Vertex(glm::vec4(-0.5f, 0.0f, -0.5f, 1.0f), normDown, white, glm::vec2(0.0f, 0.0f)),  // 1
			Vertex(glm::vec4( 0.5f, 0.0f, -0.5f, 1.0f), normDown, white, glm::vec2(1.0f, 0.0f)),  // 2
			Vertex(glm::vec4( 0.5f, 0.0f,  0.5f, 1.0f), normDown, white, glm::vec2(1.0f, 1.0f)),  // 3

			// Front face (+Z side) - 3 vertices
			Vertex(glm::vec4(-0.5f, 0.0f,  0.5f, 1.0f), normFront, white, glm::vec2(0.0f, 0.0f)), // 4
			Vertex(glm::vec4( 0.5f, 0.0f,  0.5f, 1.0f), normFront, white, glm::vec2(1.0f, 0.0f)), // 5
			Vertex(glm::vec4( 0.0f, 0.8f,  0.0f, 1.0f), normFront, white, glm::vec2(0.5f, 1.0f)), // 6

			// Right face (+X side) - 3 vertices
			Vertex(glm::vec4( 0.5f, 0.0f,  0.5f, 1.0f), normRight, white, glm::vec2(0.0f, 0.0f)), // 7
			Vertex(glm::vec4( 0.5f, 0.0f, -0.5f, 1.0f), normRight, white, glm::vec2(1.0f, 0.0f)), // 8
			Vertex(glm::vec4( 0.0f, 0.8f,  0.0f, 1.0f), normRight, white, glm::vec2(0.5f, 1.0f)), // 9

			// Back face (-Z side) - 3 vertices
			Vertex(glm::vec4( 0.5f, 0.0f, -0.5f, 1.0f), normBack, white, glm::vec2(0.0f, 0.0f)),  // 10
			Vertex(glm::vec4(-0.5f, 0.0f, -0.5f, 1.0f), normBack, white, glm::vec2(1.0f, 0.0f)),  // 11
			Vertex(glm::vec4( 0.0f, 0.8f,  0.0f, 1.0f), normBack, white, glm::vec2(0.5f, 1.0f)),  // 12

			// Left face (-X side) - 3 vertices
			Vertex(glm::vec4(-0.5f, 0.0f, -0.5f, 1.0f), normLeft, white, glm::vec2(0.0f, 0.0f)),  // 13
			Vertex(glm::vec4(-0.5f, 0.0f,  0.5f, 1.0f), normLeft, white, glm::vec2(1.0f, 0.0f)),  // 14
			Vertex(glm::vec4( 0.0f, 0.8f,  0.0f, 1.0f), normLeft, white, glm::vec2(0.5f, 1.0f)),  // 15
		};

		std::vector<unsigned int> indices = {
			// Base (counter-clockwise when seen from below)
			0, 1, 2,
			0, 2, 3,
			// Front
			4, 5, 6,
			// Right
			7, 8, 9,
			// Back
			10, 11, 12,
			// Left
			13, 14, 15
		};

		ComputeTangents(vertices, indices);
		return std::make_unique<Mesh>(vertices, indices);
	}

	std::unique_ptr<Mesh> Mesh::CreateCube()
	{
		// For proper lighting, each face needs its own vertices with correct normals
		glm::vec4 white(1.0f, 1.0f, 1.0f, 1.0f);
		
		// Face normals
		glm::vec3 normFront(0.0f, 0.0f, 1.0f);
		glm::vec3 normBack(0.0f, 0.0f, -1.0f);
		glm::vec3 normLeft(-1.0f, 0.0f, 0.0f);
		glm::vec3 normRight(1.0f, 0.0f, 0.0f);
		glm::vec3 normTop(0.0f, 1.0f, 0.0f);
		glm::vec3 normBottom(0.0f, -1.0f, 0.0f);

		std::vector<Vertex> vertices = {
			// Front face (+Z)
			Vertex(glm::vec4(-0.5f, -0.5f,  0.5f, 1.0f), normFront, white, glm::vec2(0.0f, 0.0f)),  // 0
			Vertex(glm::vec4( 0.5f, -0.5f,  0.5f, 1.0f), normFront, white, glm::vec2(1.0f, 0.0f)),  // 1
			Vertex(glm::vec4( 0.5f,  0.5f,  0.5f, 1.0f), normFront, white, glm::vec2(1.0f, 1.0f)),  // 2
			Vertex(glm::vec4(-0.5f,  0.5f,  0.5f, 1.0f), normFront, white, glm::vec2(0.0f, 1.0f)),  // 3

			// Back face (-Z)
			Vertex(glm::vec4( 0.5f, -0.5f, -0.5f, 1.0f), normBack, white, glm::vec2(0.0f, 0.0f)),   // 4
			Vertex(glm::vec4(-0.5f, -0.5f, -0.5f, 1.0f), normBack, white, glm::vec2(1.0f, 0.0f)),   // 5
			Vertex(glm::vec4(-0.5f,  0.5f, -0.5f, 1.0f), normBack, white, glm::vec2(1.0f, 1.0f)),   // 6
			Vertex(glm::vec4( 0.5f,  0.5f, -0.5f, 1.0f), normBack, white, glm::vec2(0.0f, 1.0f)),   // 7

			// Left face (-X)
			Vertex(glm::vec4(-0.5f, -0.5f, -0.5f, 1.0f), normLeft, white, glm::vec2(0.0f, 0.0f)),   // 8
			Vertex(glm::vec4(-0.5f, -0.5f,  0.5f, 1.0f), normLeft, white, glm::vec2(1.0f, 0.0f)),   // 9
			Vertex(glm::vec4(-0.5f,  0.5f,  0.5f, 1.0f), normLeft, white, glm::vec2(1.0f, 1.0f)),   // 10
			Vertex(glm::vec4(-0.5f,  0.5f, -0.5f, 1.0f), normLeft, white, glm::vec2(0.0f, 1.0f)),   // 11

			// Right face (+X)
			Vertex(glm::vec4( 0.5f, -0.5f,  0.5f, 1.0f), normRight, white, glm::vec2(0.0f, 0.0f)),  // 12
			Vertex(glm::vec4( 0.5f, -0.5f, -0.5f, 1.0f), normRight, white, glm::vec2(1.0f, 0.0f)),  // 13
			Vertex(glm::vec4( 0.5f,  0.5f, -0.5f, 1.0f), normRight, white, glm::vec2(1.0f, 1.0f)),  // 14
			Vertex(glm::vec4( 0.5f,  0.5f,  0.5f, 1.0f), normRight, white, glm::vec2(0.0f, 1.0f)),  // 15

			// Top face (+Y)
			Vertex(glm::vec4(-0.5f,  0.5f,  0.5f, 1.0f), normTop, white, glm::vec2(0.0f, 0.0f)),    // 16
			Vertex(glm::vec4( 0.5f,  0.5f,  0.5f, 1.0f), normTop, white, glm::vec2(1.0f, 0.0f)),    // 17
			Vertex(glm::vec4( 0.5f,  0.5f, -0.5f, 1.0f), normTop, white, glm::vec2(1.0f, 1.0f)),    // 18
			Vertex(glm::vec4(-0.5f,  0.5f, -0.5f, 1.0f), normTop, white, glm::vec2(0.0f, 1.0f)),    // 19

			// Bottom face (-Y)
			Vertex(glm::vec4(-0.5f, -0.5f, -0.5f, 1.0f), normBottom, white, glm::vec2(0.0f, 0.0f)), // 20
			Vertex(glm::vec4( 0.5f, -0.5f, -0.5f, 1.0f), normBottom, white, glm::vec2(1.0f, 0.0f)), // 21
			Vertex(glm::vec4( 0.5f, -0.5f,  0.5f, 1.0f), normBottom, white, glm::vec2(1.0f, 1.0f)), // 22
			Vertex(glm::vec4(-0.5f, -0.5f,  0.5f, 1.0f), normBottom, white, glm::vec2(0.0f, 1.0f)), // 23
		};

		std::vector<unsigned int> indices = {
			// Front
			0, 1, 2, 2, 3, 0,
			// Back
			4, 5, 6, 6, 7, 4,
			// Left
			8, 9, 10, 10, 11, 8,
			// Right
			12, 13, 14, 14, 15, 12,
			// Top
			16, 17, 18, 18, 19, 16,
			// Bottom
			20, 21, 22, 22, 23, 20
		};

		ComputeTangents(vertices, indices);
		return std::make_unique<Mesh>(vertices, indices);
	}

	std::unique_ptr<Mesh> Mesh::CreatePlane(float size, float uvRepeat)
	{
		float half = size / 2.0f;
		glm::vec4 white(1.0f, 1.0f, 1.0f, 1.0f);
		glm::vec3 normUp(0.0f, 1.0f, 0.0f);

		// U grows towards -X. Seen from above, with +Z at the top, that is left to right
		std::vector<Vertex> vertices = {
			Vertex(glm::vec4(-half, 0.0f, -half, 1.0f), normUp, white, glm::vec2(uvRepeat, 0.0f)),
			Vertex(glm::vec4( half, 0.0f, -half, 1.0f), normUp, white, glm::vec2(0.0f, 0.0f)),
			Vertex(glm::vec4( half, 0.0f,  half, 1.0f), normUp, white, glm::vec2(0.0f, uvRepeat)),
			Vertex(glm::vec4(-half, 0.0f,  half, 1.0f), normUp, white, glm::vec2(uvRepeat, uvRepeat)),
		};

		// Counter-clockwise when seen from above
		std::vector<unsigned int> indices = {
			0, 3, 2,
			2, 1, 0
		};

		ComputeTangents(vertices, indices);
		return std::make_unique<Mesh>(vertices, indices);
	}

	std::unique_ptr<Mesh> Mesh::CreateSphere(float radius, int segments)
	{
		// Generate UV sphere with proper normals for PBR lighting
		std::vector<Vertex> vertices;
		std::vector<unsigned int> indices;

		glm::vec4 white(1.0f, 1.0f, 1.0f, 1.0f);
		const float PI = 3.14159265359f;

		// Generate vertices
		for (int y = 0; y <= segments; ++y)
		{
			for (int x = 0; x <= segments; ++x)
			{
				// Spherical coordinates
				float xSegment = static_cast<float>(x) / static_cast<float>(segments);
				float ySegment = static_cast<float>(y) / static_cast<float>(segments);
				
				float xPos = std::cos(xSegment * 2.0f * PI) * std::sin(ySegment * PI);
				float yPos = std::cos(ySegment * PI);
				float zPos = std::sin(xSegment * 2.0f * PI) * std::sin(ySegment * PI);

				glm::vec3 position(xPos * radius, yPos * radius, zPos * radius);
				glm::vec3 normal(xPos, yPos, zPos);  // Normal = position normalized (unit sphere)
				// Seen from outside, x runs from right to left and y from top to bottom.
				// U runs from left to right and V from bottom to top, so both are reversed
				glm::vec2 texCoords(1.0f - xSegment, 1.0f - ySegment);

				vertices.emplace_back(
					glm::vec4(position, 1.0f),
					glm::normalize(normal),
					white,
					texCoords
				);
			}
		}

		// Generate indices
		for (int y = 0; y < segments; ++y)
		{
			for (int x = 0; x < segments; ++x)
			{
				unsigned int current = y * (segments + 1) + x;
				unsigned int next = current + segments + 1;

				// Two triangles per quad, counter-clockwise when seen from outside
				indices.push_back(current);
				indices.push_back(current + 1);
				indices.push_back(next);

				indices.push_back(current + 1);
				indices.push_back(next + 1);
				indices.push_back(next);
			}
		}

		ComputeTangents(vertices, indices);
		return std::make_unique<Mesh>(vertices, indices);
	}
}

