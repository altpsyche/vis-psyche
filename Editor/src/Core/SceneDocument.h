// Editor/src/Core/SceneDocument.h
// Chapter 67e: Scene Documents — what is saved of the open scene, and what is not.
// Chapter 67f: Never Losing Work — a scene that is not saved from the beginning, and a file that others change.
// Chapter 69b: Editing Entities — AddSun, AddSky and ListPrefabs.
// Chapter 69c: Changes in Copies — the changed parts, for the marks in the hierarchy.
// Chapter 69d: Missing Prefabs — each scene can be saved, and the name of the scene says which files are missing.
// Chapter 70: Inspector — ListFiles.
// Chapter 70c: Values of Materials — materials with unsaved values belong to what is saved.
// Chapter 72d: Changing Files — Rename and GetUnsaved.

#pragma once

#include "AssetFiles.h"

#include <VizEngine/Core/FileWatch.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneRuntime.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace Editor
{
	using PartChangeMap = std::map<VizEngine::UUID, VizEngine::PartChanges>;

	/**
	 * Knows the text of the scene when it was saved for the last time. If the scene has another text now, it has changed.
	 * So nobody has to report a change, and undoing one makes the scene clean again.
	 */
	class SceneDocument
	{
	public:
		explicit SceneDocument(VizEngine::SceneRuntime& runtime) : m_Runtime(runtime) {}

		/** After loading. The file can look different, because people edit it. So this is the text of the scene, not of the file. */
		void MarkSaved();

		/** After loading a text that is in no scene file. The scene counts as changed until it is saved (Chapter 67f). */
		void MarkUnsaved();

		/** Looks at the whole scene and at all materials: about 1 ms for the street with 468 entities (Chapter 69c). Not in each frame. */
		void Compare();

		// The results of the last Compare()
		bool IsChanged() const { return IsSceneChanged() || !m_ChangedMaterials.empty(); }
		bool IsSceneChanged() const { return m_IsChanged; }  // Without materials (Chapter 70c)
		const std::vector<std::string>& GetChangedMaterials() const { return m_ChangedMaterials; }  // Material files and prefabs
		const std::string& GetMaterialText() const { return m_MaterialText; }
		const std::string& GetText() const { return m_Text; }    // Chapter 67f
		const PartChangeMap& GetPartChanges() const { return m_PartChanges; }  // Chapter 69c
		const std::set<std::string>& GetMissingPrefabs() const { return m_MissingPrefabs; }  // Chapter 69d

		/** All materials get the values of their files again (Chapter 70c). */
		void RevertMaterials();

		/**
		 * Also writes the changed materials.
		 * @param path Such as "assets/scenes/street.scene". It becomes the path of the scene
		 * @return False if something was not written. The log says why
		 */
		bool Save(const std::string& path);

		/**
		 * True once after somebody else has written other contents into the scene file (Chapter 67f).
		 * Call it a few times per second.
		 */
		bool HasFileChanged();

		// Chapter 72d
		/**
		 * After files got other names, also inside of the scene file. What was not saved is still not saved.
		 * @param path Of the scene. Empty if its own file is gone
		 */
		void Rename(const NewNames& names, const std::string& path);

		/** The scene and the materials, if they are different from their files. By path, or "New Scene". */
		std::map<std::string, std::string> GetUnsaved() const;

		const std::string& GetPath() const { return m_Runtime.GetScenePath(); }

		/** Without folder and ending. */
		std::string GetName() const;

	private:
		void WatchFile();

		VizEngine::SceneRuntime& m_Runtime;
		std::string m_Saved;
		std::string m_Text;
		bool m_IsChanged = false;
		PartChangeMap m_PartChanges;  // Chapter 69c
		std::set<std::string> m_MissingPrefabs;  // Chapter 69d

		// Chapter 70c
		std::vector<std::string> m_ChangedMaterials;
		std::string m_MaterialText;
		std::vector<std::shared_ptr<const void>> m_Kept;  // Nobody else may use a changed material any more. It has to stay until it is saved

		// Chapter 67f
		VizEngine::FileWatch m_Watch;
		std::string m_WatchedPath;
		std::string m_FileText;
	};

	// Also for the menu Create (Chapter 69b)
	void AddSun(entt::registry& registry, entt::entity entity);
	void AddSky(entt::registry& registry, entt::entity entity);

	/** A camera, a sun and a sky, without any file. */
	void MakeNewScene(VizEngine::Scene& scene);

	/** All files of the project with this ending, such as ".material", in the order of the alphabet (Chapter 70). */
	std::vector<std::string> ListFiles(const std::string& ending);

	/** The scenes of the project, such as "assets/scenes/street.scene", in the order of the alphabet. */
	std::vector<std::string> ListScenes();

	/** The same for prefabs, such as "assets/prefabs/lamp.prefab" (Chapter 69b). */
	std::vector<std::string> ListPrefabs();

	/** All folders of the project where a scene can be, such as "assets/scenes". That one is always there. */
	std::vector<std::string> ListFolders();
}
