// Editor/src/Main.cpp
// Chapter 67b: The Editor Program — starts the editor: Editor MyGame.paths.json
// Not with EntryPoint.h, because the editor keeps its files in a folder of its own, and shows the log.

#include "EditorApp.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/Log.h>

#include <memory>

#ifdef VP_PLATFORM_WINDOWS
int wmain(int argc, wchar_t** argv)
#else
int main(int argc, char** argv)
#endif
{
	using VizEngine::Paths;

	// One log, one layout and one set of settings for all projects
	Paths::SetUserFolder("Editor");
	const std::string pathError = Paths::Init(argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::path());

	const auto history = std::make_shared<Editor::LogHistory>();
	VizEngine::Log::Init(Paths::GetUserFile(".log"), { history });
	if (!pathError.empty())
	{
		VP_CORE_CRITICAL("{}", pathError);
		return 1;
	}

	VizEngine::EngineConfig config;
	config.Title = Paths::GetProjectName() + " - VizPsyche Editor";
	config.Width = 1600;
	config.Height = 900;
	config.SceneInWindow = false;  // The viewport shows it

	return VizEngine::Engine::Get().Run(std::make_unique<Editor::EditorApp>(history), config) ? 0 : 1;
}
