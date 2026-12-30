// Editor/src/Main.cpp
// Chapter 67b: The Editor Program — starts the editor: Editor MyGame.paths.json
// Chapter 72i: Creating and Opening Projects — also Editor MyGame.vizproject, or without an argument a list of projects.
// Chapter 72j: Building the Code — goes on without the game if its library cannot be loaded.
// Chapter 73c: Export — Editor --export Release MyGame.vizproject opens no window.
// Chapter 73d: Pack Files — Editor --pack folder Gems.1.pack
// Chapter 73e: Versions and Tools — a project of another version is not opened without a question.
// Chapter 73f: Release 0.1 — an icon.
// Not with EntryPoint.h, because the editor keeps its files in a folder of its own, and shows the log.

#include "EditorApp.h"
#include "Core/ExportCommand.h"
#include "Core/PackTools.h"
#include "Core/Programs.h"
#include "Core/ProjectList.h"
#include "Core/ProjectVersion.h"
#include "StartScreen.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/Log.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

using VizEngine::Paths;

// Chapter 72i
static std::string ToText(const std::filesystem::path& path) { return Paths::ToUtf8(path.generic_u8string()); }

static std::filesystem::path FindResources()
{
	// In a build folder, CMake has written a paths file next to the program. An installed editor has none (Chapter 68)
	if (Paths::Init().empty()) return Paths::Resolve("resources");
	return Paths::GetProgramFile().parent_path().parent_path() / "share/vizpsyche/resources";
}

// Chapter 73c
static int ExportGame(const std::vector<std::string>& arguments, const std::filesystem::path& resources)
{
	VizEngine::Log::Init(Paths::GetUserFile(".export.log"));  // An editor that is open has the other one
	const auto command = Editor::ExportCommand::Read(arguments);
	if (!command)
	{
		VP_ERROR("This is how to export a game: {}", Editor::ExportCommand::Usage);
		return 1;
	}
	const auto toPath = [](const std::string& text) { return std::filesystem::path(std::u8string(text.begin(), text.end())); };
	const std::string file = Editor::FindProjectFile(toPath(command->Project));
	const std::string fault = file.empty() ? "There is no project " + command->Project : Paths::OpenProject(toPath(file), resources);
	if (!fault.empty())
	{
		VP_ERROR("{}", fault);
		return 1;
	}
	// Chapter 73e
	const Editor::VersionFit fit = Editor::CompareVersions(Editor::ReadProjectVersion(toPath(file)), Editor::GetEngineVersion());
	if (fit == Editor::VersionFit::Newer) VP_WARN("The project was made for a newer version of the engine");
	if (fit == Editor::VersionFit::Older)
	{
		VP_ERROR("The project was made for an older version of the engine. Open it once in the editor, which updates it");
		return 1;
	}
	return command->Run() ? 0 : 1;
}

// Chapter 73d
static int MakePack(int argc, const std::filesystem::path& folder, const std::filesystem::path& file)
{
	VizEngine::Log::Init(Paths::GetUserFile(".export.log"));
	const std::string fault = argc == 4 ? Editor::PackFolder(folder, file) : "This is how to make a pack: Editor --pack folder Gems.1.pack";
	if (fault.empty()) VP_INFO("The pack is ready: {}", Paths::ToUtf8(file));
	else VP_ERROR("{}", fault);
	return fault.empty() ? 0 : 1;
}

#ifdef VP_PLATFORM_WINDOWS
int wmain(int argc, wchar_t** argv)
#else
int main(int argc, char** argv)
#endif
{
	// One log, one layout and one set of settings for all projects
	Paths::SetUserFolder("Editor");
	const std::filesystem::path argument = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::path();
	const std::filesystem::path resources = FindResources();
	if (argument == Editor::ExportCommand::Argument)  // Chapter 73c
	{
		std::vector<std::string> arguments;
		for (int i = 2; i < argc; i++) arguments.push_back(Paths::ToUtf8(argv[i]));
		return ExportGame(arguments, resources);
	}
	if (argument == "--pack") return MakePack(argc, argc == 4 ? argv[2] : argv[1], argc == 4 ? argv[3] : argv[1]);  // Chapter 73d
	Editor::ProjectList projects{ Editor::GetProjectListFile() };
	projects.Load();

	// The first start in a build folder: an example is better than an empty list
	if (const std::string example = ToText(Paths::GetProjectFile()); !example.empty() && projects.Get().empty())
		projects.Add({ example });

	std::string pathError, projectFile;
	if (argument.extension() == ".json")
		pathError = Paths::Init(argument);
	else
	{
		if (argument.empty() && projects.Options.OpenLast)
			projectFile = projects.GetLast();
		else if (!argument.empty() && argument != Editor::StartScreen::Argument)
		{
			projectFile = Editor::FindProjectFile(argument);
			if (projectFile.empty()) pathError = "There is no project " + ToText(argument);
		}
		if (pathError.empty())
			pathError = Paths::OpenProject(std::filesystem::path(std::u8string(projectFile.begin(), projectFile.end())), resources);
	}
	const std::string projectError = pathError;
	const std::string question = pathError.empty() && !projectFile.empty() && projects.NeedsAnswer(projectFile) ? projectFile : "";  // Chapter 73e
	if (!pathError.empty() || !question.empty())
		pathError = Paths::OpenProject({}, resources);  // The list can still be shown, with a message

	const auto history = std::make_shared<Editor::LogHistory>();
	VizEngine::Log::Init(Paths::GetUserFile(".log"), { history });
	if (!projectError.empty())
		VP_CORE_ERROR("{}", projectError);
	if (!pathError.empty())
	{
		VP_CORE_CRITICAL("{}", pathError);
		return 1;
	}

	VizEngine::EngineConfig config;
	config.Width = 1600;
	config.Height = 900;
	config.Icon = "resources/editor/icon.png";  // Chapter 73f
	config.SceneInWindow = false;  // The viewport shows it
	config.NeedsGame = false;      // Its code can have a mistake that somebody wants to correct (Chapter 72j)

	std::optional<std::string> next;  // The argument for another start of this program
	std::unique_ptr<VizEngine::Application> app;
	if (Paths::GetProjectFile().empty())
	{
		config.Title = "Projects - VizPsyche Editor";
		app = std::make_unique<Editor::StartScreen>(next, projectError, question);
	}
	else
	{
		config.Title = Paths::GetProjectName() + " - VizPsyche Editor";
		projects.NoteOpened(ToText(Paths::GetProjectFile()));
		app = std::make_unique<Editor::EditorApp>(history, next);
	}
	if (!VizEngine::Engine::Get().Run(std::move(app), config)) return 1;
	return !next || Editor::StartProgram({ ToText(Paths::GetProgramFile()), *next }) ? 0 : 1;
}
