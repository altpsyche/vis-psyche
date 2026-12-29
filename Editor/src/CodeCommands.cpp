// Editor/src/CodeCommands.cpp

#include "CodeCommands.h"
#include "Core/Programs.h"
#include "Icons.h"
#include "Panels/ConsolePanel.h"
#include "SceneFiles.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Engine.h>
#include <VizEngine/Log.h>

#include <imgui.h>
#include <spdlog/fmt/fmt.h>

#include <utility>

namespace Editor
{
	using VizEngine::Engine;
	using VizEngine::Paths;

	static constexpr const char* s_Source = "Build";  // In the console

	static std::string Count(size_t count, const char* what) { return fmt::format("{} {}{}", count, what, count == 1 ? "" : "s"); }

	// Who has opened the project with a paths file also builds it. That file names the library
	static std::filesystem::path FindOurPackage() { return Paths::GetGameLibrary().empty() ? FindPackage(Paths::GetProgramFile()) : std::filesystem::path(); }

	CodeCommands::CodeCommands(SceneFiles& files, ConsolePanel& console)
		: m_Files(files), m_Console(console), m_Build(Paths::GetProjectFile(), FindOurPackage())
	{
	}

	void CodeCommands::Create(std::function<void()> showConsole)
	{
		m_ShowConsole = std::move(showConsole);
		const std::vector<spdlog::sink_ptr>& sinks = VizEngine::Log::GetClientLogger()->sinks();
		m_Log = std::make_shared<spdlog::logger>(s_Source, sinks.begin(), sinks.end());

		m_Console.FindPlace = [this](const std::string& line)
		{
			const auto place = FindCodePlace(line);
			const std::filesystem::path file = place ? m_Build.FindFile(place->File) : std::filesystem::path();
			return file.empty() ? "" : fmt::format("{}, line {}", Paths::ToUtf8(file.filename()), place->Line);
		};
		m_Console.OpenPlace = [this](const std::string& line)
		{
			if (const auto place = FindCodePlace(line)) Open(m_Build.FindFile(place->File), place->Line);
		};

		m_Build.OnStart = [this] { m_Console.Forget(s_Source); };  // Its mistakes may be corrected now
		m_Build.OnLine = [this](BuildLevel level, const std::string& line)
		{
			m_Log->log(level == BuildLevel::Error ? spdlog::level::err : level == BuildLevel::Warning ? spdlog::level::warn : spdlog::level::info, "{}", line);
		};
		m_Build.OnEnd = [this] { OnEnd(); };

		if (!m_Build.IsPossible())
		{
			if (Paths::GetGameLibrary().empty() && HasGameCode(Paths::GetProjectFile().parent_path()))
				VP_WARN("The code of this project cannot be built. There is no lib/cmake/VizPsyche next to the folder of the editor");
			return;
		}
		if (const std::filesystem::path library = m_Build.FindLibrary(); !library.empty())
			Engine::Get().LoadGame(library);
		if (m_Build.Options.AtOpening)
			m_Build.Start();
	}

	void CodeCommands::AddCommands(std::vector<Command>& commands)
	{
		const auto isPossible = [this] { return m_Build.IsPossible(); };
		commands.push_back({ "Game", "Build", "Ctrl+B", [this] { m_Build.Start(); }, {}, isPossible });
		commands.back().Icon = [] { return Icons::Build; };
		commands.push_back({ "Game", "Build Everything Again", "", [this] { m_Build.StartAgain(); }, {}, isPossible });
		commands.push_back({ "Game", "Stop the Build", "", [this] { m_Build.Stop(); }, {}, [this] { return m_Build.IsWorking(); } });
		commands.push_back({ "Game", "Open the Code", "", [this] { Open(Paths::GetProjectFile().parent_path(), 0); } });
	}

	void CodeCommands::Open(const std::filesystem::path& path, int line)
	{
		if (!OpenCode(m_Build.Options.CodeEditor, Paths::ToUtf8(path), line))
			m_Files.ShowMessage(m_Build.Options.CodeEditor.empty() ? "No code editor was found. Write the command of yours into the preferences, at Code."
				: "The code editor cannot be started. Its command is in the preferences, at Code.");
	}

	void CodeCommands::OnEnd()
	{
		if (m_Build.GetState() == BuildState::Failed)
		{
			if (m_Build.Options.ShowConsole && m_Build.CountMistakes() > 0) ShowMistake();
			return;
		}
		const std::filesystem::path library = m_Build.FindLibrary();
		if (library.empty())
			m_Log->warn("The build has made no game. CMakeLists.txt needs vizpsyche_add_game() with the file of this project");
		else if (library != Paths::GetGameLibrary())
			Engine::Get().LoadGame(library);  // Otherwise the engine notices the new build itself (Chapter 66e)
	}

	void CodeCommands::ShowMistake()
	{
		m_ShowConsole();
		m_Console.ShowError(s_Source);
	}

	void CodeCommands::Update(const Theme& theme)
	{
		m_Build.Update(ImGui::GetTime());
		DrawState(theme);
	}

	void CodeCommands::DrawState(const Theme& theme)
	{
		const size_t mistakes = m_Build.CountMistakes(), warnings = m_Build.CountWarnings();
		const bool hasFailed = m_Build.GetState() == BuildState::Failed;
		if (!m_Build.IsWorking() && !hasFailed && warnings == 0) return;
		if (!ImGui::BeginMainMenuBar()) return;  // It goes on after the buttons of the game

		if (m_Build.IsWorking())
		{
			const float progress = m_Build.GetProgress();
			const std::string text = progress > 0.0f ? fmt::format("Building {:.0f} %", 100.0f * progress) : "Building...";
			ImGui::ProgressBar(progress, ImVec2(10.0f * ImGui::GetFontSize(), 0.0f), text.c_str());
		}
		else
		{
			const glm::vec3 color = hasFailed ? theme.Error : theme.Warning;
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(color.r, color.g, color.b, 1.0f));
			ImGui::Text("%s %s", Icons::Warning, (mistakes > 0 ? Count(mistakes, "mistake") : hasFailed ? "Not built" : Count(warnings, "warning")).c_str());
			ImGui::PopStyleColor();
		}
		if (ImGui::IsItemHovered())
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		ImGui::SetItemTooltip("Code of the game. Click: show the console");
		if (ImGui::IsItemClicked())
			ShowMistake();
		ImGui::EndMainMenuBar();
	}
}
