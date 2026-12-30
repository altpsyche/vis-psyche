// Editor/src/Core/ProjectVersion.cpp

#include "ProjectVersion.h"
#include "FileChanges.h"
#include "Trash.h"

#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/ProjectSettings.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <regex>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static std::string ReadText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return stream ? std::string(std::istreambuf_iterator<char>(stream), {}) : "";
	}

	std::string GetEngineVersion()
	{
		const std::string version = VP_ENGINE_VERSION;
		return version.substr(0, version.rfind('.'));
	}

	// "0.10" is newer than "0.9", so they are compared as numbers
	static std::pair<int, int> ToNumbers(const std::string& version)
	{
		const size_t point = version.find('.');
		return { std::atoi(version.c_str()), point == std::string::npos ? 0 : std::atoi(version.c_str() + point + 1) };
	}

	VersionFit CompareVersions(const std::string& project, const std::string& engine)
	{
		const std::pair<int, int> theirs = ToNumbers(project), ours = ToNumbers(engine);
		return theirs == ours ? VersionFit::Same : theirs < ours ? VersionFit::Older : VersionFit::Newer;
	}

	std::string ReadProjectVersion(const fs::path& projectFile)
	{
		VizEngine::ProjectSettings project;
		VizEngine::ReadProject(ReadText(projectFile), project);
		return project.Engine;
	}

	std::string UpdateProject(const fs::path& projectFile)
	{
		const std::string before = ReadText(projectFile);
		VizEngine::ProjectSettings project;
		if (const std::string fault = VizEngine::ReadProject(before, project); !fault.empty()) return fault;

		// First this file. If it fails, the project still has its old version, and the question comes again
		const fs::path code = projectFile.parent_path() / "CMakeLists.txt";
		const std::string commands = ReadText(code);
		const std::string updated = std::regex_replace(commands, std::regex(R"((find_package\s*\(\s*VizPsyche)\s+[0-9.]+)"), "$1");
		if (updated != commands)
		{
			const fs::path next = fs::path(code) += ".new";
			std::error_code error;
			if (!WriteText(next, updated)) return Paths::ToUtf8(next) + " cannot be written";
			if (!MoveToTrash(code))
			{
				fs::remove(next, error);
				return Paths::ToUtf8(code) + " cannot be moved to the trash, so nothing was changed";
			}
			fs::rename(next, code, error);
			if (error) return Paths::ToUtf8(next) + " cannot get the name CMakeLists.txt. The old one is in the trash";
		}

		project.Engine = GetEngineVersion();
		return WriteText(projectFile, VizEngine::WriteProject(before, project)) ? "" : Paths::ToUtf8(projectFile) + " cannot be written";
	}
}
