// VizEngine/src/VizEngine/Core/Mesh.cpp

#include "Mesh.h"
#include "VizEngine/Log.h"

#include <cmath>

namespace VizEngine
{
    // =========================================================================
    // Tangent Computation (Chapter 34: Normal Mapping)
    // =========================================================================
    static void ComputeTangents(std::vector<Vertex>& vertices,
                                const std::vector<unsigned int>& indices)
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

            // Our shapes count V from the bottom of the image, glTF from the top. Turn it around, so that
            // a material fits both (Chapter 56b). The tangents stay: they point the same way on the surface
            v.TexCoords.y = 1.0f - v.TexCoords.y;
        }
    }

    Mesh::Mesh(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices)
        : m_Bounds(Bounds::FromVertices(vertices)), m_Triangles(Triangles::FromVertices(vertices, indices))
    {
        // Create the VAO and the vertex buffer
        m_VertexArray = std::make_unique<VertexArray>();
        m_VertexBuffer = std::make_unique<VertexBuffer>(
            vertices.data(), vertices.size() * sizeof(Vertex));

        // Configure the layout. This also binds the VAO
        VertexBufferLayout layout;
        layout.Push<float>(4);  // Position (vec4)
        layout.Push<float>(3);  // Normal
        layout.Push<float>(4);  // Color
        layout.Push<float>(2);  // TexCoords
        layout.Push<float>(3);  // Tangent (Chapter 34)
        layout.Push<float>(3);  // Bitangent (Chapter 34)

        m_VertexArray->LinkVertexBuffer(*m_VertexBuffer, layout);

        // The index buffer comes last, because the bound VAO remembers it.
        // Created earlier, it would replace the index buffer of another mesh's VAO
        m_IndexBuffer = std::make_unique<IndexBuffer>(
            indices.data(), static_cast<unsigned int>(indices.size()));

        VP_CORE_TRACE("Mesh created: {} vertices, {} indices",
            vertices.size(), indices.size());
    }

    void Mesh::Bind() const
    {
        m_VertexArray->Bind();
        m_IndexBuffer->Bind();
    }

    void Mesh::Unbind() const
    {
        m_VertexArray->Unbind();
    }

    std::unique_ptr<Mesh> Mesh::CreateCube()
    {
        // 6 faces × 4 vertices = 24 vertices, each face has its own normal
        // Index pattern per face: { base+0, base+1, base+2,  base+2, base+3, base+0 }
        std::vector<Vertex> vertices = {
            // Front face (z = +0.5, normal = (0, 0, 1))
            {{-0.5f, -0.5f,  0.5f, 1.0f}, { 0,  0,  1}, {1, 1, 1, 1}, {0, 0}},
            {{ 0.5f, -0.5f,  0.5f, 1.0f}, { 0,  0,  1}, {1, 1, 1, 1}, {1, 0}},
            {{ 0.5f,  0.5f,  0.5f, 1.0f}, { 0,  0,  1}, {1, 1, 1, 1}, {1, 1}},
            {{-0.5f,  0.5f,  0.5f, 1.0f}, { 0,  0,  1}, {1, 1, 1, 1}, {0, 1}},

            // Back face (z = -0.5, normal = (0, 0, -1))
            {{ 0.5f, -0.5f, -0.5f, 1.0f}, { 0,  0, -1}, {1, 1, 1, 1}, {0, 0}},
            {{-0.5f, -0.5f, -0.5f, 1.0f}, { 0,  0, -1}, {1, 1, 1, 1}, {1, 0}},
            {{-0.5f,  0.5f, -0.5f, 1.0f}, { 0,  0, -1}, {1, 1, 1, 1}, {1, 1}},
            {{ 0.5f,  0.5f, -0.5f, 1.0f}, { 0,  0, -1}, {1, 1, 1, 1}, {0, 1}},

            // Top face (y = +0.5, normal = (0, 1, 0))
            {{-0.5f,  0.5f,  0.5f, 1.0f}, { 0,  1,  0}, {1, 1, 1, 1}, {0, 0}},
            {{ 0.5f,  0.5f,  0.5f, 1.0f}, { 0,  1,  0}, {1, 1, 1, 1}, {1, 0}},
            {{ 0.5f,  0.5f, -0.5f, 1.0f}, { 0,  1,  0}, {1, 1, 1, 1}, {1, 1}},
            {{-0.5f,  0.5f, -0.5f, 1.0f}, { 0,  1,  0}, {1, 1, 1, 1}, {0, 1}},

            // Bottom face (y = -0.5, normal = (0, -1, 0))
            {{-0.5f, -0.5f, -0.5f, 1.0f}, { 0, -1,  0}, {1, 1, 1, 1}, {0, 0}},
            {{ 0.5f, -0.5f, -0.5f, 1.0f}, { 0, -1,  0}, {1, 1, 1, 1}, {1, 0}},
            {{ 0.5f, -0.5f,  0.5f, 1.0f}, { 0, -1,  0}, {1, 1, 1, 1}, {1, 1}},
            {{-0.5f, -0.5f,  0.5f, 1.0f}, { 0, -1,  0}, {1, 1, 1, 1}, {0, 1}},

            // Right face (x = +0.5, normal = (1, 0, 0))
            {{ 0.5f, -0.5f,  0.5f, 1.0f}, { 1,  0,  0}, {1, 1, 1, 1}, {0, 0}},
            {{ 0.5f, -0.5f, -0.5f, 1.0f}, { 1,  0,  0}, {1, 1, 1, 1}, {1, 0}},
            {{ 0.5f,  0.5f, -0.5f, 1.0f}, { 1,  0,  0}, {1, 1, 1, 1}, {1, 1}},
            {{ 0.5f,  0.5f,  0.5f, 1.0f}, { 1,  0,  0}, {1, 1, 1, 1}, {0, 1}},

            // Left face (x = -0.5, normal = (-1, 0, 0))
            {{-0.5f, -0.5f, -0.5f, 1.0f}, {-1,  0,  0}, {1, 1, 1, 1}, {0, 0}},
            {{-0.5f, -0.5f,  0.5f, 1.0f}, {-1,  0,  0}, {1, 1, 1, 1}, {1, 0}},
            {{-0.5f,  0.5f,  0.5f, 1.0f}, {-1,  0,  0}, {1, 1, 1, 1}, {1, 1}},
            {{-0.5f,  0.5f, -0.5f, 1.0f}, {-1,  0,  0}, {1, 1, 1, 1}, {0, 1}},
        };

        std::vector<unsigned int> indices;
        for (unsigned int i = 0; i < 6; i++)
        {
            unsigned int base = i * 4;
            indices.push_back(base + 0);
            indices.push_back(base + 1);
            indices.push_back(base + 2);
            indices.push_back(base + 2);
            indices.push_back(base + 3);
            indices.push_back(base + 0);
        }

        ComputeTangents(vertices, indices);
        return std::make_unique<Mesh>(vertices, indices);
    }

    std::unique_ptr<Mesh> Mesh::CreatePlane(float size, float uvRepeat)
    {
        float half = size / 2.0f;
        // UVs above 1 repeat the texture (GL_REPEAT, Chapter 11), so it stays sharp on a large plane
        // U grows towards -X. Seen from above, with +Z at the top, that is left to right
        std::vector<Vertex> vertices = {
            {{-half, 0.0f, -half, 1.0f}, {0, 1, 0}, {1, 1, 1, 1}, {uvRepeat, 0}},
            {{ half, 0.0f, -half, 1.0f}, {0, 1, 0}, {1, 1, 1, 1}, {0, 0}},
            {{ half, 0.0f,  half, 1.0f}, {0, 1, 0}, {1, 1, 1, 1}, {0, uvRepeat}},
            {{-half, 0.0f,  half, 1.0f}, {0, 1, 0}, {1, 1, 1, 1}, {uvRepeat, uvRepeat}},
        };
        // Counter-clockwise when seen from above
        std::vector<unsigned int> indices = { 0, 3, 2, 2, 1, 0 };
        ComputeTangents(vertices, indices);
        return std::make_unique<Mesh>(vertices, indices);
    }

    std::unique_ptr<Mesh> Mesh::CreatePyramid()
    {
        // Square pyramid: base at y=0, apex at y=0.8
        // Base corners: (±0.5, 0, ±0.5), Apex: (0, 0.8, 0)
        // Side normals: outward-facing, pre-normalized
        // For a 1×1 base and height=0.8: normal = (0, 0.5, 0.8) / sqrt(0.89)
        //   s = 0.5300 (Y component), c = 0.8480 (XZ component)
        const float s = 0.5300f;
        const float c = 0.8480f;

        std::vector<Vertex> vertices = {
            // Front face (facing +Z)
            {{-0.5f, 0.0f,  0.5f, 1.0f}, { 0,  s,  c}, {1, 1, 1, 1}, {0.0f, 0.0f}},
            {{ 0.5f, 0.0f,  0.5f, 1.0f}, { 0,  s,  c}, {1, 1, 1, 1}, {1.0f, 0.0f}},
            {{ 0.0f, 0.8f,  0.0f, 1.0f}, { 0,  s,  c}, {1, 1, 1, 1}, {0.5f, 1.0f}},

            // Back face (facing -Z)
            {{ 0.5f, 0.0f, -0.5f, 1.0f}, { 0,  s, -c}, {1, 1, 1, 1}, {0.0f, 0.0f}},
            {{-0.5f, 0.0f, -0.5f, 1.0f}, { 0,  s, -c}, {1, 1, 1, 1}, {1.0f, 0.0f}},
            {{ 0.0f, 0.8f,  0.0f, 1.0f}, { 0,  s, -c}, {1, 1, 1, 1}, {0.5f, 1.0f}},

            // Right face (facing +X)
            {{ 0.5f, 0.0f,  0.5f, 1.0f}, { c,  s,  0}, {1, 1, 1, 1}, {0.0f, 0.0f}},
            {{ 0.5f, 0.0f, -0.5f, 1.0f}, { c,  s,  0}, {1, 1, 1, 1}, {1.0f, 0.0f}},
            {{ 0.0f, 0.8f,  0.0f, 1.0f}, { c,  s,  0}, {1, 1, 1, 1}, {0.5f, 1.0f}},

            // Left face (facing -X)
            {{-0.5f, 0.0f, -0.5f, 1.0f}, {-c,  s,  0}, {1, 1, 1, 1}, {0.0f, 0.0f}},
            {{-0.5f, 0.0f,  0.5f, 1.0f}, {-c,  s,  0}, {1, 1, 1, 1}, {1.0f, 0.0f}},
            {{ 0.0f, 0.8f,  0.0f, 1.0f}, {-c,  s,  0}, {1, 1, 1, 1}, {0.5f, 1.0f}},

            // Base face (facing -Y, quad)
            {{-0.5f, 0.0f, -0.5f, 1.0f}, { 0, -1,  0}, {1, 1, 1, 1}, {0.0f, 0.0f}},
            {{ 0.5f, 0.0f, -0.5f, 1.0f}, { 0, -1,  0}, {1, 1, 1, 1}, {1.0f, 0.0f}},
            {{ 0.5f, 0.0f,  0.5f, 1.0f}, { 0, -1,  0}, {1, 1, 1, 1}, {1.0f, 1.0f}},
            {{-0.5f, 0.0f,  0.5f, 1.0f}, { 0, -1,  0}, {1, 1, 1, 1}, {0.0f, 1.0f}},
        };

        std::vector<unsigned int> indices = {
            0, 1, 2,      // Front
            3, 4, 5,      // Back
            6, 7, 8,      // Right
            9, 10, 11,    // Left
            12, 13, 14,   14, 15, 12,  // Base quad
        };

        ComputeTangents(vertices, indices);
        return std::make_unique<Mesh>(vertices, indices);
    }

    std::unique_ptr<Mesh> Mesh::CreateSphere(float radius, int segments)
    {
        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;

        const glm::vec4 white(1.0f, 1.0f, 1.0f, 1.0f);
        const float PI = 3.14159265359f;

        // Generate vertices: rings from the top (y = 0) to the bottom (y = segments)
        for (int y = 0; y <= segments; ++y)
        {
            for (int x = 0; x <= segments; ++x)
            {
                float xSegment = static_cast<float>(x) / static_cast<float>(segments);
                float ySegment = static_cast<float>(y) / static_cast<float>(segments);

                // Spherical coordinates
                float xPos = std::cos(xSegment * 2.0f * PI) * std::sin(ySegment * PI);
                float yPos = std::cos(ySegment * PI);
                float zPos = std::sin(xSegment * 2.0f * PI) * std::sin(ySegment * PI);

                // On a unit sphere, the position is also the normal
                glm::vec3 normal(xPos, yPos, zPos);

                // Seen from outside, x runs from right to left and y from top to bottom.
                // U runs from left to right and V from bottom to top, so both are reversed
                glm::vec2 texCoords(1.0f - xSegment, 1.0f - ySegment);

                vertices.emplace_back(
                    glm::vec4(normal * radius, 1.0f),
                    normal,
                    white,
                    texCoords
                );
            }
        }

        // Generate indices: two triangles per quad
        for (int y = 0; y < segments; ++y)
        {
            for (int x = 0; x < segments; ++x)
            {
                unsigned int current = static_cast<unsigned int>(y * (segments + 1) + x);
                unsigned int next = current + static_cast<unsigned int>(segments + 1);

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

}  // namespace VizEngine
