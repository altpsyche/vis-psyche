// Editor/src/Core/MaterialEditing.h
// Chapter 70c: Values of Materials — where the materials of some entities live, and who shares them.
// Chapter 72g: Materials — materials without an entity, and new material files.

#pragma once

#include "AssetFiles.h"
#include "FieldEditing.h"

#include <VizEngine/Core/Scene.h>

#include <memory>
#include <string>
#include <vector>

namespace Editor
{
	struct MaterialInfo
	{
		std::string Name;                // Of the main one
		int Count = 0;                   // How many different ones
		std::vector<std::string> Files;  // Material files and prefabs. Those in the scene file have none
		Entities Users;                  // Everybody in the scene who has one of them
		std::string Fault;               // Why their values cannot be changed. Empty if they can
	};

	/** @param link The field of the owner that points to the material, such as MeshRenderer and Material */
	MaterialInfo DescribeMaterials(VizEngine::Scene& scene, const Entities& entities, const VizEngine::ComponentType& owner, const VizEngine::ComponentField& link);

	/** The entities get copies that belong to the scene. Those that share a material now still do afterwards. */
	void MakeUnique(entt::registry& registry, const Entities& entities, const VizEngine::ComponentType& owner, const VizEngine::ComponentField& link);

	// ----- Chapter 72g -----

	/** Everybody in the scene who has one of these. */
	Entities FindMaterialUsers(VizEngine::Scene& scene, const std::vector<std::string>& ids);

	/** Writes it and gives it the name of the file, as after loading it. */
	bool SaveNewMaterial(const std::shared_ptr<VizEngine::Material>& material, const std::string& path);

	/**
	 * Writes the material of the first entity into a new file.
	 * One that belongs to the scene is that file from now on, for everybody who has it. One from another file stays there,
	 * and those of the entities that have it get a copy.
	 */
	bool SaveMaterialAs(VizEngine::Scene& scene, const Entities& entities, const VizEngine::ComponentType& owner, const VizEngine::ComponentField& link, const std::string& path);

	/**
	 * Materials that the user has chosen by their IDs. All our functions for values work with entities,
	 * so each material gets one, in a scene that nobody sees.
	 */
	class ChosenMaterials
	{
	public:
		/** The first one is the main one. */
		void Set(const std::vector<std::string>& ids);

		/** Once per frame. The materials can be other objects now (Chapter 72d), and their files can be gone. */
		void Update();
		void Rename(const NewNames& names);

		bool IsEmpty() const { return m_IDs.empty(); }
		const std::vector<std::string>& GetIDs() const { return m_IDs; }
		VizEngine::Scene& GetScene() { return m_Scene; }
		const Entities& GetEntities() const { return m_Entities; }

		// The field with the material
		static const VizEngine::ComponentType& GetOwner();
		static const VizEngine::ComponentField& GetLink();

	private:
		std::vector<std::string> m_IDs;
		VizEngine::Scene m_Scene;
		Entities m_Entities;
	};
}
