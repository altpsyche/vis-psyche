// Editor/src/Core/SceneDocument.cpp

#include "SceneDocument.h"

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

	// Calls the function with each file and folder of the project, as a path that begins with "assets"
	template <typename Function>
	static void ForEachEntry(Function function)
	{
		const fs::path root = Paths::Resolve("assets");
		std::error_code error;
		for (fs::recursive_directory_iterator i(root, fs::directory_options::skip_permission_denied, error), end; !error && i != end; i.increment(error))
			function(*i, "assets/" + Paths::ToUtf8(i->path().lexically_relative(root)));
	}

	static std::vector<std::string> Sort(std::vector<std::string> paths)
	{
		for (std::string& path : paths)
			path = Paths::Clean(path);  // With / on every system
		std::sort(paths.begin(), paths.end());
		return paths;
	}

	std::vector<std::string> ListFiles(const std::string& ending)
	{
		std::vector<std::string> files;
		ForEachEntry([&](const fs::directory_entry& entry, const std::string& path)
		{
			std::error_code error;
			if (path.ends_with(ending) && entry.is_regular_file(error)) files.push_back(path);
		});
		return Sort(std::move(files));
	}

	std::vector<std::string> ListScenes() { return ListFiles(".scene"); }
	std::vector<std::string> ListPrefabs() { return ListFiles(".prefab"); }

	std::vector<std::string> ListFolders()
	{
		std::vector<std::string> folders = { "assets", "assets/scenes" };
		ForEachEntry([&](const fs::directory_entry& entry, const std::string& path)
		{
			std::error_code error;
			if (entry.is_directory(error) && path != "assets/scenes") folders.push_back(path);
		});
		return Sort(std::move(folders));
	}
}
