// Editor/src/CodeCommands.h
// Chapter 72j: Building the Code — commands for the code of the project, and what the user sees of a build.
// Chapter 73b: Editing Actions — Open is public.
// Chapter 73c: Export — GetOptions added.

#pragma once

#include "Commands.h"
#include "Core/GameBuild.h"
#include "Core/Theme.h"

#include <VizEngine/Core/FieldFile.h>

#include <spdlog/logger.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Editor
{
	class ConsolePanel;
	class SceneFiles;

	class CodeCommands
	{
	public:
		CodeCommands(SceneFiles& files, ConsolePanel& console);

		/** In OnCreate(), after the options are loaded. Gives the engine the game of the last build, and starts the next one. */
		void Create(std::function<void()> showConsole);

		void AddCommands(std::vector<Command>& commands);
		void DescribeOptions(VizEngine::FieldFile& file) { DescribeBuildOptions(file, m_Build.Options); }

		/** In each frame. Also draws the state into the menu bar. */
		void Update(const Theme& theme);

		bool IsWorking() const { return m_Build.IsWorking(); }
		const BuildOptions& GetOptions() const { return m_Build.Options; }  // Chapter 73c

		/** In the code editor of the user. @param line 0: a folder */
		void Open(const std::filesystem::path& path, int line);

	private:
		void OnEnd();
		void ShowMistake();
		void DrawState(const Theme& theme);

		SceneFiles& m_Files;
		ConsolePanel& m_Console;
		GameBuild m_Build;
		std::shared_ptr<spdlog::logger> m_Log;  // Writes where the others do, under a name of its own
		std::function<void()> m_ShowConsole;
	};
}
