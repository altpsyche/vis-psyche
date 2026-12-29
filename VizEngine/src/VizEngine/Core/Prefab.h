// VizEngine/src/VizEngine/Core/Prefab.h
// Chapter 60: Prefabs — a branch of a scene as a file, and copies that stay linked to it.
// Chapter 60b: Editing Prefabs — copies follow their file, changes go back into it, and a prefab can contain others.
// Chapter 65: Scene Runtime — ShowMissingPrefabs added.
// Chapter 66: Behaviours — those of a copy end before it changes.
// Chapter 69c: Changes in Copies — each part keeps its own values.
// Chapter 69d: Missing Prefabs — copies wait for their file or take another one, and new parts go into the file at once.
// Chapter 70b: Values of Copies — one value goes back to the file or into it, and a single deleted part comes back.
// Chapter 70c: Values of Materials — FindMaterialFile.
// Chapter 70d: Lists and Prefab References — AddPrefab and IsPrefabMissing for a field.
// Chapter 70e: Undo System — ReadPrefabFile and RestorePrefabFile.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/UUID.h"
#include <entt/entity/entity.hpp>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace VizEngine
{
	class Scene;
	struct Material;
	struct Prefab;

	/**
	 * Write an entity and everything below it to a new file, and turn the branch into a copy of it.
	 * The entities stay the same. Refused if the file exists, or if the entity is already a copy or a part of one.
	 * Copies further down stay linked (Chapter 60b).
	 * @param path Such as "assets/prefabs/lamp.prefab"
	 */
	VizEngine_API bool SaveAsPrefab(Scene& scene, entt::entity entity, const std::string& path);

	/**
	 * Add a copy at the origin, with the rotation and the scale that the prefab has.
	 * @return Its root, or entt::null if the file is missing or broken
	 */
	VizEngine_API entt::entity AddPrefab(Scene& scene, const std::string& path);

	/** The same for a field of a component (Chapter 70d). It takes the newest version of the file. */
	VizEngine_API entt::entity AddPrefab(Scene& scene, const std::shared_ptr<const Prefab>& prefab);

	/**
	 * Cut the link: from now on the scene file contains the whole branch. The entities keep their IDs.
	 * Copies inside stay linked, and the parts of those get new IDs, because an ID starts at the outermost copy (Chapter 60b).
	 * Not possible while a file is missing (Chapter 69d).
	 * @param root The root of a copy that is not inside another one (Chapter 60b)
	 */
	VizEngine_API void UnpackPrefab(Scene& scene, entt::entity root);

	/**
	 * Bring all copies up to date whose file has changed, or a file inside of it (Chapter 60b). Call it once per frame,
	 * before Scene::UpdateWorldTransforms(). Entities that are still in the file keep their handle,
	 * and all of them keep their own values (Chapter 69c).
	 * All behaviours of the copy end before, and start again (Chapter 66).
	 * If a missing file is there again, its copies get their parts, and everything that pointed to these parts does so again (Chapter 69d).
	 */
	VizEngine_API void UpdatePrefabs(Scene& scene);

	/**
	 * Write the parts of a copy into its file. All other copies follow with the next UpdatePrefabs() (Chapter 60b).
	 * Entities of the scene below the copy are left out, see AddToPrefab().
	 * @param root The root of any copy, also of one inside another copy
	 * @param withRootValues Also write the own values of the root. Never its Name, Transform, Disabled and hidden fields
	 * @return False if that is not possible, for example because the prefab would contain itself
	 */
	VizEngine_API bool ApplyToPrefab(Scene& scene, entt::entity root, bool withRootValues = false);

	/**
	 * Throw away all changes of a copy and its parts, except for the Name, Transform, Disabled and hidden fields of its root (Chapter 60b).
	 * @param root The root of a copy that is not inside another one
	 */
	VizEngine_API void RevertPrefab(Scene& scene, entt::entity root);

	/** Throw away the changes of a single part (Chapter 69c). Parts below it that are gone only come back with the whole copy. */
	VizEngine_API void RevertPart(Scene& scene, entt::entity part);

	/** A part that is gone, with everything below it (Chapter 70b). */
	struct GonePart
	{
		UUID InFile;  // Its ID in the file of the outermost copy
		std::string Name;
	};

	/** What is different at a part, or at the root of a copy (Chapter 69c). */
	struct PartChanges
	{
		std::vector<std::string> Values;  // Such as "PointLight.Range", or "PointLight" for a component that is new or gone
		std::vector<GonePart> Gone;       // Of an outermost root
	};

	/**
	 * All changes in the copies of the scene, by the ID of the entity (Chapter 69c). Not for each frame.
	 * Also the values of outermost roots, except for those that ApplyToPrefab() never writes (Chapter 70b).
	 */
	VizEngine_API std::map<UUID, PartChanges> GetPartChanges(Scene& scene);

	// ----- One change (Chapter 70b). The value has a name as in PartChanges -----

	/** The entity gets the value of the file again. No behaviour starts again. @return False if there is no such value */
	VizEngine_API bool RevertValue(Scene& scene, entt::entity entity, const std::string& value);

	/** Bring back a part with everything below it, as in the file. @param part From PartChanges::Gone */
	VizEngine_API void RestorePart(Scene& scene, entt::entity root, const UUID& part);

	/**
	 * Why ApplyValue() cannot write it. Empty if it can.
	 * @param copy One of GetPrefabCopies() of the entity. It says which file
	 */
	VizEngine_API std::string CheckApply(Scene& scene, entt::entity entity, entt::entity copy, const std::string& value);

	/** Write this value into the file, and nothing else. All other copies follow. */
	VizEngine_API bool ApplyValue(Scene& scene, entt::entity entity, entt::entity copy, const std::string& value);

	/** Take a part that is gone out of the file too, with everything below it. */
	VizEngine_API bool ApplyRemoval(Scene& scene, entt::entity root, const UUID& part);

	/** A file further out that has its own value for this, so that ApplyValue() changes nothing at this entity. Empty if there is none. */
	VizEngine_API std::string FindOtherValue(Scene& scene, entt::entity entity, entt::entity copy, const std::string& value);

	// ----- Older versions of a file (Chapter 70e) -----

	/** The whole file as it is now. Empty if there is none. */
	VizEngine_API std::string ReadPrefabFile(const std::string& path);

	/**
	 * The file gets this text again. Only materials that were saved since then keep their values, because they are saved
	 * on their own (Chapter 70c), and values that are not saved stay unsaved. Copies follow with the next UpdatePrefabs(), and new ones take the text at once.
	 * @param expected What the file should contain. If its entities are others, somebody else has changed it, and nothing happens
	 * @param text From ReadPrefabFile(). Empty: delete the file
	 */
	VizEngine_API bool RestorePrefabFile(const std::string& path, const std::string& expected, const std::string& text);

	/** For people. Only for a field, not for a whole component. */
	struct ValueTexts
	{
		std::string InFile;
		std::string InCopy;
	};
	VizEngine_API ValueTexts GetValueTexts(Scene& scene, entt::entity entity, entt::entity copy, const std::string& value);

	/**
	 * Write an entity of the scene that is directly below a copy into the file, with everything below, and make it a part (Chapter 60b).
	 * Nothing else of the copy is written (Chapter 69d).
	 * @param copy One of GetPrefabCopies() of its parent. entt::null: the first one
	 * @return False if that is not possible, for example for the active camera
	 */
	VizEngine_API bool AddToPrefab(Scene& scene, entt::entity entity, entt::entity copy = entt::null);

	/** The roots of all copies that the entity belongs to, from the inside to the outside (Chapter 60b). Can start with the entity itself. */
	VizEngine_API std::vector<entt::entity> GetPrefabCopies(const Scene& scene, entt::entity entity);

	/** What ApplyToPrefab() with withRootValues would write for the root, such as "Spin.Speed" (Chapter 60b). */
	VizEngine_API std::vector<std::string> GetOwnValues(Scene& scene, entt::entity root);

	/** The file that the entity comes from. Empty for an entity of the scene. */
	VizEngine_API std::string GetPrefabPath(const Scene& scene, entt::entity entity);

	/** True for the root of a copy whose file is missing. There is nothing below it. */
	VizEngine_API bool IsPrefabMissing(const Scene& scene, entt::entity entity);

	/** The same for a field of a component (Chapter 70d). False if the field is empty. */
	VizEngine_API bool IsPrefabMissing(const std::shared_ptr<const Prefab>& prefab);

	/** False if the file of the copy is missing, or a file inside of it (Chapter 69d). */
	VizEngine_API bool IsPrefabComplete(const Scene& scene, entt::entity root);

	/** The missing files, also of copies inside other copies (Chapter 69d). */
	VizEngine_API std::set<std::string> GetMissingPrefabs(const Scene& scene);

	/** What UseOtherPrefab() would do (Chapter 69d). */
	struct OtherPrefab
	{
		int Copies = 0;           // That are not inside another one. The others belong to a prefab file
		int LostParts = 0;        // Changed parts that the other file does not have
		int References = 0;       // All that point to a missing part, whatever its file is
		int FoundReferences = 0;  // Those that the other file has
	};
	VizEngine_API OtherPrefab CheckOtherPrefab(Scene& scene, const std::string& missing, const std::string& path);

	/**
	 * All copies of a missing file become copies of another one, for example because somebody has renamed it (Chapter 69d).
	 * What they have of their own stays, if the other file has a part with the same ID.
	 * Fields that point to the missing file get the other one too (Chapter 70d).
	 * @return False if the other file is missing or broken
	 */
	VizEngine_API bool UseOtherPrefab(Scene& scene, const std::string& missing, const std::string& path);

	/** Put a pink cube at each copy whose file is missing. The engine calls it after loading (Chapter 65). */
	VizEngine_API void ShowMissingPrefabs(Scene& scene);

	/** True if the material has no file of its own and all copies of this prefab share it. */
	VizEngine_API bool IsPrefabMaterial(const Scene& scene, entt::entity entity, const std::shared_ptr<Material>& material);

	/**
	 * Where the values of a material are saved (Chapter 70c): the ID of the asset, or the path of the prefab around the entity.
	 * Empty if they are in the scene file.
	 */
	VizEngine_API std::string FindMaterialFile(const Scene& scene, entt::entity entity, const std::shared_ptr<Material>& material);
}
