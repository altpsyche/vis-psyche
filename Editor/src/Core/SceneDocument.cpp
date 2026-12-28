// Editor/src/Core/SceneDocument.cpp

#include "SceneDocument.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Light.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/SceneFile.h>

#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	void SceneDocument::MarkSaved()
	{
		m_Saved = VizEngine::WriteSceneText(m_Runtime.GetScene());
		m_Fault = VizEngine::CheckScene(m_Runtime.GetScene());
		m_IsChanged = false;
	}

	void SceneDocument::Compare()
	{
		m_IsChanged = VizEngine::WriteSceneText(m_Runtime.GetScene()) != m_Saved;
		m_Fault = VizEngine::CheckScene(m_Runtime.GetScene());
	}

	bool SceneDocument::Save(const std::string& path)
	{
		if (!VizEngine::SaveScene(Paths::Resolve(path), m_Runtime.GetScene())) return false;
		m_Runtime.SetScenePath(path);
		MarkSaved();
		return true;
	}

	std::string SceneDocument::GetName() const
	{
		std::string name = m_Runtime.GetScenePath();
		if (name.empty()) return "New Scene";
		name.erase(0, name.rfind('/') + 1);
		return name.substr(0, name.rfind('.'));
	}

	void MakeNewScene(VizEngine::Scene& scene)
	{
		entt::registry& registry = scene.GetRegistry();

		// The sky takes the direction of the first light (Chapter 58c)
		const entt::entity sky = scene.Create("Sky");
		registry.emplace<VizEngine::Environment>(sky).IBLIntensity = 1.0f;
		registry.emplace<VizEngine::Atmosphere>(sky);
		registry.emplace<VizEngine::PostProcessing>(sky);
		registry.emplace<VizEngine::DirectionalLight>(scene.Create("Sun"), glm::vec3(-0.5f, -0.7f, 0.5f), glm::vec3(4.0f, 3.9f, 3.7f));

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

	std::vector<std::string> ListScenes()
	{
		std::vector<std::string> scenes;
		ForEachEntry([&](const fs::directory_entry& entry, const std::string& path)
		{
			std::error_code error;
			if (path.ends_with(".scene") && entry.is_regular_file(error)) scenes.push_back(path);
		});
		return Sort(std::move(scenes));
	}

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
