// Editor/src/Core/ExportFiles.cpp

#include "ExportFiles.h"
#include "AssetFiles.h"
#include "AssetList.h"
#include "AssetUsers.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cctype>
#include <set>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	// ----- The entry in the project file -----

	std::string ExportSettings::GetProgram() const
	{
		if (!Program.empty()) return Program;
		std::string name = Paths::GetProjectName();
		std::erase(name, ' ');
		return name;
	}

	static void Describe(VizEngine::FieldFile& file, ExportSettings& settings)
	{
		file.AddGroup("export", settings)
			.Field("program", &ExportSettings::Program)
			.Field("always", &ExportSettings::Always);
	}

	ExportSettings ReadExportSettings()
	{
		ExportSettings settings;
		VizEngine::FieldFile file(Paths::GetProjectFile());
		Describe(file, settings);
		file.Read();
		for (std::string& path : settings.Always) path = Paths::Clean(path);
		std::erase(settings.Always, "");
		return settings;
	}

	void WriteExportSettings(ExportSettings settings)
	{
		VizEngine::FieldFile file(Paths::GetProjectFile());
		Describe(file, settings);
		file.Save();
	}

	// ----- What goes along -----

	std::vector<ExportFile> ListExport(const std::vector<std::string>& always)
	{
		const ProjectFiles project = ListProject();
		std::vector<ExportFile> files;
		std::set<std::string> known;
		const auto addFile = [&](const std::string& path, const std::string& reason)
		{
			if (!known.insert(path).second) return;
			// Windows would also find it with another spelling, such as Duck.png for duck.png. A pack does not (Chapter 73d)
			const bool isMissing = !std::binary_search(project.Files.begin(), project.Files.end(), path);
			std::error_code error;
			const std::uintmax_t size = isMissing ? 0 : fs::file_size(Paths::Resolve(path), error);
			files.push_back({ path, reason, error ? 0 : size, isMissing });
		};
		const auto add = [&](std::string path, const std::string& reason)
		{
			// The shaders of the engine always go along. An absolute path is on no other computer
			while (path.ends_with('/')) path.pop_back();
			if (path != "assets" && !path.starts_with("assets/")) return;
			if (!std::binary_search(project.Folders.begin(), project.Folders.end(), path))
			{
				addFile(path, reason);
				return;
			}
			// Code such as "assets/levels/" + name can mean everything in there
			for (const std::string& file : project.Files)
				if (file.starts_with(path + "/")) addFile(file, reason);
		};

		add(Paths::Clean(Paths::GetStartScene()), "First scene");
		add(Paths::Clean(Paths::GetProject().Icon), "Icon");
		if (std::binary_search(project.Files.begin(), project.Files.end(), "assets/input.json"))
			add("assets/input.json", "Keys of the game");  // The engine reads it without being asked (Chapter 64)
		for (const std::string& path : always) add(path, "Always");
		for (const auto& [path, lines] : UserSearch().Look(project, {}).Code)
			add(path, lines.front().File + ":" + std::to_string(lines.front().Line));

		// The list grows while we go through it (Chapter 72c)
		AssetFiles reader;
		for (size_t i = 0; i < files.size(); i++)
		{
			const std::string user = files[i].Path;  // A copy, because the list can move to another place
			for (const std::string& path : reader.GetUses(user)) add(path, user);
		}
		std::sort(files.begin(), files.end(), [](const ExportFile& a, const ExportFile& b) { return a.Path < b.Path; });
		return files;
	}

	std::vector<fs::path> FindLicenses(const std::vector<ExportFile>& files)
	{
		std::set<std::string> folders;
		for (const ExportFile& file : files)
			for (std::string folder = GetFolder(file.Path); !folder.empty() && folders.insert(folder).second;) folder = GetFolder(folder);

		std::vector<fs::path> licenses;
		for (const std::string& file : ListProject().Files)
		{
			std::string name = file.substr(file.rfind('/') + 1);
			std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
			const bool isLicense = name.starts_with("LICENSE") || name.starts_with("LICENCE") || name.starts_with("COPYING") || name.starts_with("CREDITS");
			if (isLicense && folders.contains(GetFolder(file))) licenses.push_back(Paths::Resolve(file));
		}
		return licenses;
	}
}
