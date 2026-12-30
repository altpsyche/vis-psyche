// Editor/src/Core/ExportCommand.cpp

#include "ExportCommand.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Log.h>

#include <chrono>
#include <thread>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	std::optional<ExportCommand> ExportCommand::Read(const std::vector<std::string>& arguments)
	{
		ExportCommand command;
		bool hasKind = false;
		for (size_t i = 0; i < arguments.size(); i++)
		{
			const std::string& argument = arguments[i];
			if (argument == "--zip") command.Options.Zip = true;
			else if (argument == "--loose") command.Options.Pack = false;  // Chapter 73d
			else if (argument == "--to" && i + 1 < arguments.size())
			{
				// Seen from the working directory, as everybody expects in a terminal
				const std::string& folder = arguments[++i];
				command.Options.Folder = Paths::ToUtf8(fs::absolute(std::u8string(folder.begin(), folder.end())));
			}
			else if (!hasKind)
			{
				for (int kind : { ExportOptions::Release, ExportOptions::Test, ExportOptions::Debug })
					if (argument == GetExportName(kind))
					{
						command.Options.Kind = kind;
						hasKind = true;
					}
				if (!hasKind) return {};
			}
			else if (command.Project.empty() && !argument.starts_with("--")) command.Project = argument;
			else return {};
		}
		if (command.Project.empty()) return {};
		return command;
	}

	bool ExportCommand::Run() const
	{
		// The compiler and the arguments from the preferences of this user
		GameBuild build(Paths::GetProjectFile(), {});
		VizEngine::FieldFile preferences(Paths::GetUserFile(".preferences.json"));
		build.DescribeOptions(preferences);
		preferences.Read();

		GameExport game(FindPackage(Paths::GetProgramFile()));
		game.OnLine = [](BuildLevel level, const std::string& line)
		{
			if (level == BuildLevel::Error) VP_ERROR("{}", line);
			else if (level == BuildLevel::Warning) VP_WARN("{}", line);
			else VP_INFO("{}", line);
		};
		game.Start(Options, build.Options);
		while (game.IsWorking())
		{
			game.Update();
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		if (const std::string& needs = game.GetResult().Needs; !needs.empty()) VP_INFO("It needs a Linux with {}, or newer versions", needs);
		return game.GetState() == ExportState::Done;
	}
}
