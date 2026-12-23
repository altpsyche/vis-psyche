// VizEngine/src/VizEngine/Core/Model.h
// Chapter 19: Model Loader Geometry — glTF/GLB model loader for meshes.
// Chapter 20: Model Loader Materials — materials and textures added.
// Chapter 42b: glTF Material Maps — material count and index accessors added.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Material.h"
#include "VizEngine/OpenGL/Texture.h"
#include "glm.hpp"
#include <vector>
#include <memory>
#include <string>
#include <unordered_map>

namespace VizEngine
{
	/**
	 * Model represents a loaded 3D model file (glTF/GLB).
	 * 
	 * A model can contain multiple meshes and materials.
	 * Use Model::LoadFromFile() to load models.
	 * 
	 * Example:
	 *   auto model = Model::LoadFromFile("assets/helmet.glb");
	 *   for (size_t i = 0; i < model->GetMeshCount(); i++) {
	 *       scene.Add(model->GetMeshes()[i], "Helmet_" + std::to_string(i));
	 *   }
	 */
	class VizEngine_API Model
	{
	public:
		/**
		 * Load a model from a glTF or GLB file.
		 * Returns nullptr if the file is missing or cannot be parsed.
		 * A file without usable triangles gives a model without meshes: check IsValid().
		 */
		static std::unique_ptr<Model> LoadFromFile(const std::string& filepath);

		~Model() = default;

		// Prevent copying (models can be large)
		Model(const Model&) = delete;
		Model& operator=(const Model&) = delete;

		// Allow moving
		Model(Model&&) noexcept = default;
		Model& operator=(Model&&) noexcept = default;

		// Access loaded data
		const std::vector<std::shared_ptr<Mesh>>& GetMeshes() const { return m_Meshes; }
		const std::vector<Material>& GetMaterials() const { return m_Materials; }

		// Get the material index for a specific mesh (SIZE_MAX if it has no material)
		size_t GetMaterialIndexForMesh(size_t meshIndex) const;
		
		// Get the material for a specific mesh (convenience)
		const Material& GetMaterialForMesh(size_t meshIndex) const;

		// Model info
		const std::string& GetName() const { return m_Name; }
		const std::string& GetFilePath() const { return m_FilePath; }
		size_t GetMeshCount() const { return m_Meshes.size(); }
		size_t GetMaterialCount() const { return m_Materials.size(); }

		// Check if model loaded successfully
		bool IsValid() const { return !m_Meshes.empty(); }

	private:
		// Only LoadFromFile can create Models
		Model() = default;

		// Internal loading implementation (defined in cpp file)
		// We use a pimpl-like pattern to keep tinygltf out of the header
		class ModelLoader;
		friend class ModelLoader;

		std::string m_Name;
		std::string m_FilePath;
		std::string m_Directory;  // For resolving relative texture paths

		std::vector<std::shared_ptr<Mesh>> m_Meshes;
		std::vector<Material> m_Materials;
		std::vector<size_t> m_MeshMaterialIndices;  // Material index for each mesh

		// Texture cache to avoid reloading same texture
		std::unordered_map<int, std::shared_ptr<Texture>> m_TextureCache;

		// Default material for meshes without one
		static Material s_DefaultMaterial;
	};
}


