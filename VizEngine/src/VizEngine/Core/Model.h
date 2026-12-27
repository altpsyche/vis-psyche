// VizEngine/src/VizEngine/Core/Model.h
// Chapter 19: Model Loader Geometry — glTF/GLB model loader for meshes.
// Chapter 20: Model Loader Materials — materials and textures added.
// Chapter 42b: glTF Material Maps — material count and index accessors added.
// Chapter 53: Systems Architecture — nodes: which mesh belongs where.
// Chapter 55: Projects and Paths — paths begin with assets/.
// Chapter 56: Asset Manager — names of the parts, list of the textures, number of users.
// Chapter 56b: Shared Materials — the materials are shared, textures know color and data.

#pragma once

#include "VizEngine/Core.h"
#include "Mesh.h"
#include "Material.h"
#include "Transform.h"
#include <vector>
#include <memory>
#include <string>

namespace VizEngine
{
    class VizEngine_API Model
    {
    public:
        // A place in the model. It can hold meshes and be the parent of other nodes (Chapter 53)
        struct Node
        {
            std::string Name;
            int Parent = -1;       // Index of a node, -1 for none
            Transform Local;       // Relative to the parent
            size_t FirstMesh = 0;  // The meshes from FirstMesh on belong to the node
            size_t MeshCount = 0;
        };

        static std::unique_ptr<Model> LoadFromFile(const std::string& filepath);

        ~Model() = default;

        Model(const Model&) = delete;
        Model& operator=(const Model&) = delete;

        Model(Model&&) noexcept = default;
        Model& operator=(Model&&) noexcept = default;

        // Geometry
        const std::vector<std::shared_ptr<Mesh>>& GetMeshes() const { return m_Meshes; }
        size_t GetMeshCount() const { return m_Meshes.size(); }

        // Materials, by their number in the file. One more at the end is for meshes without a material (Chapter 56b)
        const std::vector<std::shared_ptr<Material>>& GetMaterials() const { return m_Materials; }

        // The material of a mesh. Whoever changes it changes it for everybody (Chapter 56b)
        const std::shared_ptr<Material>& GetMaterialForMesh(size_t meshIndex) const;

        // Nodes (Chapter 53)
        const std::vector<Node>& GetNodes() const { return m_Nodes; }

        // By their number in the file. nullptr if no material uses it, or if it could not be loaded (Chapter 56)
        // An image that is used as color and as data is loaded twice (Chapter 56b)
        const std::vector<std::shared_ptr<Texture>>& GetTextures(TextureUse use) const
        {
            return use == TextureUse::Color ? m_ColorTextures : m_DataTextures;
        }

        // The second half of an asset ID (Chapter 56). "mesh/2" is mesh 2 of the file. A mesh with
        // several materials becomes several of ours: "mesh/2", "mesh/2/1", "mesh/2/2"
        const std::string& GetMeshPart(size_t meshIndex) const { return m_MeshParts[meshIndex]; }

        // How many pointers to the meshes, materials and textures exist outside of this model (Chapter 56)
        long CountPartUsers() const;

        const std::string& GetName() const { return m_Name; }
        bool IsValid() const { return !m_Meshes.empty(); }

    private:
        Model() = default;

        std::string m_Name;

        std::vector<std::shared_ptr<Mesh>> m_Meshes;
        std::vector<std::string>           m_MeshParts;  // One for each mesh
        std::vector<std::shared_ptr<Material>> m_Materials;
        std::vector<std::shared_ptr<Texture>> m_ColorTextures;
        std::vector<std::shared_ptr<Texture>> m_DataTextures;
        std::vector<size_t>                m_MeshMaterialIndices;
        std::vector<Node>                  m_Nodes;

        class ModelLoader;
    };

}  // namespace VizEngine
