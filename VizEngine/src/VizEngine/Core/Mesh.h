// VizEngine/src/VizEngine/Core/Mesh.h
// Chapter 13: Transform and Mesh — Vertex struct, Mesh class, factory shapes (Pyramid, Cube, Plane).
// Chapter 34: Normal Mapping — Tangent and Bitangent added to Vertex for TBN matrix, CreateSphere added.
// Chapter 59: Scene Files — a mesh can stand for one that is missing.
// Chapter 62: Bounds and Frustum Culling — a mesh knows the box around it.
// Chapter 71e: Placing — it keeps its triangles in main memory, for rays.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include "Bounds.h"
#include "Triangles.h"
#include "VizEngine/OpenGL/VertexArray.h"
#include "VizEngine/OpenGL/VertexBuffer.h"
#include "VizEngine/OpenGL/IndexBuffer.h"
#include "VizEngine/OpenGL/VertexBufferLayout.h"
#include <vector>
#include <memory>

namespace VizEngine
{
    // Vertex with vec4 Position for homogeneous coordinates
    struct Vertex
    {
        glm::vec4 Position;   // w=1 for points
        glm::vec3 Normal;
        glm::vec4 Color;
        glm::vec2 TexCoords;
        glm::vec3 Tangent = glm::vec3(0.0f);    // Tangent vector for normal mapping (Chapter 34)
        glm::vec3 Bitangent = glm::vec3(0.0f);  // Bitangent vector for normal mapping (Chapter 34)

        Vertex() = default;

        Vertex(const glm::vec4& pos, const glm::vec3& norm, const glm::vec4& col, const glm::vec2& tex)
            : Position(pos), Normal(norm), Color(col), TexCoords(tex) {}

        // Convenience: vec3 position (w defaults to 1)
        Vertex(const glm::vec3& pos, const glm::vec3& norm, const glm::vec4& col, const glm::vec2& tex)
            : Position(glm::vec4(pos, 1.0f)), Normal(norm), Color(col), TexCoords(tex) {}
    };

    class VizEngine_API Mesh
    {
    public:
        Mesh(const std::vector<Vertex>& vertices, const std::vector<unsigned int>& indices);
        ~Mesh() = default;

        // No copying
        Mesh(const Mesh&) = delete;
        Mesh& operator=(const Mesh&) = delete;

        // Allow moving
        Mesh(Mesh&&) noexcept = default;
        Mesh& operator=(Mesh&&) noexcept = default;

        void Bind() const;
        void Unbind() const;

        // Accessors for Renderer.Draw()
        const VertexArray& GetVertexArray() const { return *m_VertexArray; }
        const IndexBuffer& GetIndexBuffer() const { return *m_IndexBuffer; }

        // The box around all vertices, in the space of the mesh (Chapter 62)
        const Bounds& GetBounds() const { return m_Bounds; }

        // For rays (Chapter 71e)
        const Triangles& GetTriangles() const { return m_Triangles; }

        // It is a cube in the place of a mesh that could not be loaded (Chapter 59)
        bool IsMissing() const { return m_IsMissing; }
        void MarkAsMissing() { m_IsMissing = true; }

        // Factory methods
        static std::unique_ptr<Mesh> CreatePyramid();
        static std::unique_ptr<Mesh> CreateCube();
        static std::unique_ptr<Mesh> CreatePlane(float size = 1.0f, float uvRepeat = 1.0f);
        static std::unique_ptr<Mesh> CreateSphere(float radius = 1.0f, int segments = 32);

    private:
        std::unique_ptr<VertexArray> m_VertexArray;
        std::unique_ptr<VertexBuffer> m_VertexBuffer;
        std::unique_ptr<IndexBuffer> m_IndexBuffer;
        Bounds m_Bounds;  // Chapter 62
        Triangles m_Triangles;  // Chapter 71e
        bool m_IsMissing = false;
    };

}  // namespace VizEngine
