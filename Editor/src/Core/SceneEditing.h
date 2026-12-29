// Editor/src/Core/SceneEditing.h
// Chapter 69: Scene Hierarchy — changes of the tree, and why some are impossible.
// Chapter 69b: Editing Entities — new, copied, renamed and deleted entities.
// Chapter 69c: Changes in Copies — parts of a prefab can change, but not move to another parent.
// Chapter 70b: Values of Copies — AskBeforeApply.
// Chapter 70e: Undo System — nobody has to ask before deleting any more.
// Chapter 72: Asset Browser — entities from models and meshes.

#pragma once

#include "EditorCamera.h"

#include <VizEngine/Core/Scene.h>

#include <string>
#include <vector>

namespace Editor
{
	/**
	 * Why these entities cannot go to this place. Empty if they can.
	 * @param before Comes after them. It is a child of the parent, or a root if there is no parent. entt::null: the end
	 */
	std::string CheckMove(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities, entt::entity parent, entt::entity before);

	/** Either all of them move and stay in this order, or none. Returns what CheckMove() says. */
	std::string MoveEntities(VizEngine::Scene& scene, const std::vector<entt::entity>& entities, entt::entity parent, entt::entity before, bool keepWorld);

	// =========================================================================
	// Chapter 69b
	// =========================================================================

	struct EditingOptions
	{
		bool AskBeforeDelete = false;  // There is a way back (Chapter 70e)
		bool AskBeforeApply = true;  // Only one value (Chapter 70b). A whole copy always asks
		bool NumberCopies = true;   // Duck, Duck 2, Duck 3
		bool CreateInView = true;   // In front of the camera of the editor. Otherwise at the origin
		float Distance = 5.0f;      // Meters from that camera
		float Step = 0.5f;          // The place of a new entity is a multiple of it. 0: not rounded
	};

	/** What a command has made, or why it could not. */
	struct EditResult
	{
		std::string Fault;
		std::vector<entt::entity> Entities;
	};

	// ----- Places and names -----

	/** The one that comes after it in the tree, with the same parent. entt::null if it is the last one. */
	entt::entity GetNextSibling(const VizEngine::Scene& scene, entt::entity entity);

	/** The same, but never a part of a prefab. What comes in between goes after all of them. */
	entt::entity GetPlaceAfter(const VizEngine::Scene& scene, entt::entity entity);

	/** The name, or the name with the next number that no sibling has. */
	std::string GetFreeName(const VizEngine::Scene& scene, const std::string& name, entt::entity parent);

	// ----- New entities -----

	enum class NewEntity { Empty, Cube, Sphere, Plane, Light, Sun, Camera, Sky };

	/** The place in the world where a new entity goes. */
	glm::vec3 GetNewPlace(const CameraPlace& camera, const EditingOptions& options);

	/**
	 * Below a parent, it is at the parent. An entity without a Transform always becomes a root.
	 * The first camera of a scene becomes the active one.
	 * @param place Only counts without a parent
	 */
	EditResult CreateEntity(VizEngine::Scene& scene, NewEntity kind, entt::entity parent, const glm::vec3& place, const EditingOptions& options);

	/** A copy of a prefab, such as "assets/prefabs/lamp.prefab". */
	EditResult CreateFromPrefab(VizEngine::Scene& scene, const std::string& path, entt::entity parent, const glm::vec3& place, const EditingOptions& options);

	// Chapter 72
	/** Models, prefabs and single meshes. Everything else belongs into a field, or to an object. */
	bool CanCreateFrom(const std::string& id);

	/**
	 * New entities. A prefab becomes a copy that stays linked to its file. A model becomes plain entities, one for each node.
	 * The other parameters are those of CreateEntity().
	 */
	EditResult CreateFromAsset(VizEngine::Scene& scene, const std::string& id, entt::entity parent, const glm::vec3& place, const EditingOptions& options);

	/** The entities go below a new one in the middle of them. They stay where they are in the world. */
	EditResult GroupEntities(VizEngine::Scene& scene, const std::vector<entt::entity>& entities, const EditingOptions& options);

	// ----- Copies -----

	/** Why a text cannot contain these entities. Empty if it can. */
	std::string CheckCopy(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities);

	/**
	 * Add the entities of a text from VizEngine::WriteBranches() at this place of the tree.
	 * @param before As in CheckMove()
	 * @param keepWorld If they had another parent in this scene, they stay where they are in the world
	 */
	EditResult PasteEntities(VizEngine::Scene& scene, const std::string& text, entt::entity parent, entt::entity before, bool keepWorld,
		const EditingOptions& options);

	/** Each copy has the parent of its original, and comes after the last of these entities there. */
	EditResult DuplicateEntities(VizEngine::Scene& scene, const std::vector<entt::entity>& entities, const EditingOptions& options);

	// ----- Changing and deleting -----

	std::string RenameEntity(VizEngine::Scene& scene, entt::entity entity, const std::string& name);

	/** What would be gone. */
	struct Loss
	{
		int Entities = 0;            // With everything below
		int References = 0;          // Fields of other entities that point to one of them
		bool HasActiveCamera = false;
	};
	Loss CountLoss(VizEngine::Scene& scene, const std::vector<entt::entity>& entities);

	/** Returns the entity that is selected next: a sibling, or the parent. */
	entt::entity DeleteEntities(VizEngine::Scene& scene, const std::vector<entt::entity>& entities);
}
