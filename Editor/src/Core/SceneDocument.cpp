// Editor/src/Core/SceneDocument.cpp

#include "SceneDocument.h"
#include "AssetList.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/SceneFile.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Assets;
	using VizEngine::Paths;

	void SceneDocument::MarkSaved()
	{
		m_Saved.clear();
		Compare();
		m_Saved = m_Text;
		m_IsChanged = false;
		WatchFile();
	}

	void SceneDocument::MarkUnsaved()
	{
		m_Saved.clear();  // No scene has this text
		Compare();
		WatchFile();
	}

	void SceneDocument::Compare()
	{
		std::string text = VizEngine::WriteSceneText(m_Runtime.GetScene());
		if (text != m_Text)  // The text contains all changes, so without another text, they are the same (Chapter 69c)
			m_PartChanges = VizEngine::GetPartChanges(m_Runtime.GetScene());
		m_Text = std::move(text);
		m_IsChanged = m_Text != m_Saved;
		m_MissingPrefabs = VizEngine::GetMissingPrefabs(m_Runtime.GetScene());

		// Chapter 70c
		m_ChangedMaterials = Assets::GetChangedMaterials();
		m_MaterialText = Assets::WriteChangedMaterials();
		m_Kept.clear();
		for (const std::string& path : m_ChangedMaterials)
		{
			if (path.ends_with(".prefab")) m_Kept.push_back(Assets::GetPrefab(path));
			else m_Kept.push_back(Assets::GetMaterial(path));
		}
	}

	void SceneDocument::RevertMaterials()
	{
		for (const std::string& path : Assets::GetChangedMaterials()) Assets::RevertMaterials(path);
		Compare();
	}

	bool SceneDocument::Save(const std::string& path)
	{
		if (!VizEngine::SaveScene(Paths::Resolve(path), m_Runtime.GetScene())) return false;
		m_Runtime.SetScenePath(path);
		m_WatchedPath.clear();  // This change is our own
		bool isDone = true;
		for (const std::string& material : Assets::GetChangedMaterials()) isDone &= Assets::SaveMaterials(material);
		MarkSaved();
		return isDone;
	}

	// Not the scene in it: git also writes files again that are the same as before
	static std::string ReadFile(const std::string& path)
	{
		std::ifstream stream(Paths::Resolve(path), std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	void SceneDocument::WatchFile()
	{
		// The same file goes on. Otherwise we would miss a change that comes together with a new build of the game
		if (GetPath() == m_WatchedPath) return;
		m_WatchedPath = GetPath();
		m_Watch = {};
		m_FileText.clear();
		if (m_WatchedPath.empty()) return;
		m_Watch.Add(Paths::Resolve(m_WatchedPath));
		m_FileText = ReadFile(m_WatchedPath);
	}

	bool SceneDocument::HasFileChanged()
	{
		if (!m_Watch.HasChanged()) return false;
		const std::string old = std::exchange(m_FileText, ReadFile(m_WatchedPath));
		return m_FileText != old;
	}

	// Chapter 72d
	void SceneDocument::Rename(const NewNames& names, const std::string& path)
	{
		m_Saved = path.empty() ? "" : ReplaceNames(m_Saved, names);
		m_Text = ReplaceNames(m_Text, names);
		m_Kept.clear();
		m_ChangedMaterials.clear();  // The next Compare() finds them again
		m_Runtime.SetScenePath(path);
		m_WatchedPath.clear();  // Its file was written by us
		WatchFile();
	}

	std::map<std::string, std::string> SceneDocument::GetUnsaved() const
	{
		std::map<std::string, std::string> texts;
		if (m_IsChanged) texts[GetPath().empty() ? "New Scene" : GetPath()] = m_Text;
		if (m_ChangedMaterials.empty()) return texts;
		const std::map<std::string, std::string> materials = Assets::GetMaterialTexts();
		for (const std::string& path : m_ChangedMaterials)
			if (const auto text = materials.find(path); text != materials.end()) texts[path] = text->second;
		return texts;
	}

	std::string SceneDocument::GetName() const
	{
		std::string name = m_Runtime.GetScenePath();
		if (name.empty()) return "New Scene";
		name.erase(0, name.rfind('/') + 1);
		return name.substr(0, name.rfind('.'));
	}

	void AddSun(entt::registry& registry, entt::entity entity)
	{
		registry.emplace<VizEngine::DirectionalLight>(entity, glm::vec3(-0.5f, -0.7f, 0.5f), glm::vec3(4.0f, 3.9f, 3.7f));
	}

	void AddSky(entt::registry& registry, entt::entity entity)
	{
		registry.emplace<VizEngine::Environment>(entity).IBLIntensity = 1.0f;
		registry.emplace<VizEngine::Atmosphere>(entity);
		registry.emplace<VizEngine::PostProcessing>(entity);
	}

	void MakeNewScene(VizEngine::Scene& scene)
	{
		entt::registry& registry = scene.GetRegistry();

		// The sky takes the direction of the first light (Chapter 58c)
		AddSky(registry, scene.Create("Sky"));
		AddSun(registry, scene.Create("Sun"));

		const entt::entity camera = scene.Create("Camera");
		registry.emplace<VizEngine::Transform>(camera, glm::vec3(0.0f, 1.7f, -8.0f));
		registry.emplace<VizEngine::CameraLens>(camera);
		scene.SetActiveCamera(camera);
	}

	std::vector<std::string> ListFiles(const std::string& ending)
	{
		std::vector<std::string> files = ListProject().Files;  // Chapter 72
		std::erase_if(files, [&](const std::string& file) { return !file.ends_with(ending); });
		return files;
	}

	std::vector<std::string> ListScenes() { return ListFiles(".scene"); }
	std::vector<std::string> ListPrefabs() { return ListFiles(".prefab"); }

	std::vector<std::string> ListFolders()
	{
		std::vector<std::string> folders = ListProject().Folders;
		const auto place = std::lower_bound(folders.begin(), folders.end(), "assets/scenes");
		if (place == folders.end() || *place != "assets/scenes")
			folders.insert(place, "assets/scenes");
		return folders;
	}
}
