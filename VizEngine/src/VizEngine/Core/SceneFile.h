// VizEngine/src/VizEngine/Core/SceneFile.h
// Chapter 59: Scene Files — a whole scene as one JSON file.
// Chapter 60: Prefabs — copies of a prefab are links, and a scene with a missing one is not saved.
// Chapter 67e: Scene Documents — a scene as text in memory, and why it cannot be saved.
// Chapter 69b: Editing Entities — some entities as text, and back into a scene.
// Chapter 69c: Changes in Copies — the changed parts of a copy are saved too.
// Chapter 69d: Missing Prefabs — each scene can be saved, also without the files of its prefabs.
// Chapter 70: Inspector — one component as text.

#pragma once

#include "VizEngine/Core.h"
#include <entt/entity/entity.hpp>
#include <filesystem>
#include <string>
#include <vector>

namespace VizEngine
{
	class Scene;

	/**
	 * Write all entities except those that are Transient or below one. The scene is saved as it is now.
	 * Files of materials are not written, see Assets::SaveMaterial().
	 * A copy of a prefab is saved as a link (Chapter 60) with everything that is different at its root and
	 * at its parts (Chapter 69c).
	 * If the prefab file is missing, everything that the scene says about it stays as it was (Chapter 69d).
	 * @return False if that is not possible. Then the old file is unchanged
	 */
	VizEngine_API bool SaveScene(const std::filesystem::path& file, Scene& scene);

	/**
	 * Replace everything in the scene by the contents of the file. All handles are invalid after this.
	 * What makes no sense in the file is left out, and the log says why.
	 * @return False if there is no such file, or if it is not a scene. Then the scene is unchanged
	 */
	VizEngine_API bool LoadScene(const std::filesystem::path& file, Scene& scene);

	/**
	 * What SaveScene() would write now, letter by letter (Chapter 67e). Two equal texts are two equal scenes.
	 */
	VizEngine_API std::string WriteSceneText(Scene& scene);

	/**
	 * LoadScene() for a text (Chapter 67e).
	 * @param name Only for the log
	 */
	VizEngine_API bool ReadSceneText(const std::string& text, const std::string& name, Scene& scene);

	/**
	 * These entities and everything below them, in the format of a scene file (Chapter 69b). Transient ones are left out.
	 * A part of a prefab copy whose root is not among them becomes an entity of its own.
	 * @param entities None of them is below another one
	 */
	VizEngine_API std::string WriteBranches(Scene& scene, const std::vector<entt::entity>& entities);

	/**
	 * Add the entities of such a text, or of a whole scene file, to the scene (Chapter 69b). All get new IDs, and references
	 * between them follow. A parent or a reference outside of the text stays if the scene has that entity.
	 * @param name Only for the log
	 * @return Those without a parent in the text. Empty if the text makes no sense or needs a prefab that is not there.
	 * Then the scene is unchanged
	 */
	VizEngine_API std::vector<entt::entity> ReadBranches(const std::string& text, const std::string& name, Scene& scene);

	/**
	 * One component of an entity as text, or only one of its fields (Chapter 70). Empty if there is no such component,
	 * or if it is not saved. The text contains a material without a file too.
	 */
	VizEngine_API std::string WriteComponent(Scene& scene, entt::entity entity, const std::string& component, const std::string& field = "");

	/**
	 * The name of the component in such a text. Empty if it is another text, or if nobody has registered the component.
	 * @param field The text must have a value for it. Empty: for any field
	 */
	VizEngine_API std::string FindComponent(const std::string& text, const std::string& field = "");

	/**
	 * These entities get the values of the text (Chapter 70). An entity without the component gets a new one.
	 * @param name Only for the log
	 * @param field Read only this one. Empty: all that the text contains
	 */
	VizEngine_API bool ReadComponent(const std::string& text, const std::string& name, Scene& scene, const std::vector<entt::entity>& entities,
		const std::string& field = "");
}
