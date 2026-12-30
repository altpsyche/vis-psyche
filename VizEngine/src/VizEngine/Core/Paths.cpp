// VizEngine/src/VizEngine/Core/Paths.cpp

#include "Paths.h"
#include "Files.h"
#include "VizEngine/Log.h"

#include "json.hpp"  // Comes with tinygltf

#include <cstdlib>
#include <optional>
#include <utility>

#ifdef _WIN32
	#include <windows.h>
#endif

namespace fs = std::filesystem;
using nlohmann::json;

namespace VizEngine
{
	fs::path Paths::s_Resources;
	fs::path Paths::s_Assets;
	fs::path Paths::s_ProjectFile;
	ProjectSettings Paths::s_Project;
	fs::path Paths::s_GameLibrary;
	std::string Paths::s_Export;
	std::string Paths::s_UserFolder;

	// JSON files and our source code are UTF-8. A path made from a std::string is not, on Windows
	static fs::path FromUtf8(const std::string& text)
	{
		return fs::path(std::u8string(text.begin(), text.end()));
	}

	fs::path Paths::GetProgramFile()
	{
#ifdef _WIN32
		std::wstring name(32767, L'\0');  // The longest path that Windows allows
		name.resize(GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size())));
		return name;
#else
		std::error_code error;
		return fs::read_symlink("/proc/self/exe", error);
#endif
	}

	// Where the system wants the files that programs write for a user
	static fs::path GetDataFolder()
	{
#ifdef _WIN32
		const wchar_t* appData = _wgetenv(L"APPDATA");
		return appData ? appData : L"";
#else
		const char* data = std::getenv("XDG_DATA_HOME");
		if (data && fs::path(data).is_absolute())
			return data;
		const char* home = std::getenv("HOME");
		return home && *home ? fs::path(home) / ".local/share" : fs::path();
#endif
	}


	// Empty if the entry is missing or is not a text
	static std::string ReadText(const json& object, const char* key)
	{
		const auto entry = object.find(key);
		return entry != object.end() && entry->is_string() ? entry->get<std::string>() : "";
	}

	// Fills the text, or returns what is wrong with the file
	static std::string ReadFile(const fs::path& file, std::string& text)
	{
		std::optional<std::string> data = Files::Read(file);  // Chapter 73d
		if (!data)
			return "There is no file " + Paths::ToUtf8(file);
		text = std::move(*data);
		return "";
	}

	// The same for a JSON object
	static std::string ReadObject(const fs::path& file, json& object)
	{
		std::string text;
		if (const std::string error = ReadFile(file, text); !error.empty())
			return error;
		object = json::parse(text, nullptr, false);  // false: no exception, the result is not an object
		return object.is_object() ? "" : Paths::ToUtf8(file) + " is not a valid JSON object";
	}


	std::string Paths::Init(fs::path file)
	{
		if (file.empty())
			file = GetProgramFile().replace_extension(".paths.json");

		// The paths file: where is the engine, where is the project, where is the code of the game?
		// Relative paths start at the file. An absolute path replaces everything before the slash
		json paths;
		std::string error = ReadObject(file, paths);
		if (error.empty())
			error = OpenProject(file.parent_path() / FromUtf8(ReadText(paths, "project")), file.parent_path() / FromUtf8(ReadText(paths, "engine")));
		if (!error.empty())
			return error;
		const std::string library = ReadText(paths, "library");  // Chapter 66d
		s_GameLibrary = library.empty() ? fs::path() : file.parent_path() / FromUtf8(library);
		s_Export = ReadText(paths, "export");  // Chapter 73c
		return "";
	}

	std::string Paths::OpenProject(const fs::path& projectFile, const fs::path& resources)
	{
		s_Resources = resources;
		s_Assets = s_ProjectFile = s_GameLibrary = fs::path();
		s_Project = {};
		s_Export.clear();

		Files::ForgetPacks();  // Chapter 73d
		if (const std::string fault = Files::GetFault(s_Resources); !fault.empty())
			return fault;
		if (!Files::Exists(s_Resources / "shaders"))
			return "No shaders of the engine in " + ToUtf8(s_Resources);
		if (projectFile.empty())
			return "";

		std::string text;
		if (const std::string error = ReadFile(projectFile, text); !error.empty())
			return error;
		ProjectSettings project;  // Chapter 73
		if (const std::string error = ReadProject(text, project); !error.empty())
			return ToUtf8(projectFile) + ": " + error;
		s_Project = project;
		s_ProjectFile = fs::absolute(projectFile).lexically_normal();  // Chapter 72d
		s_Assets = s_ProjectFile.parent_path() / FromUtf8(project.Assets);

		return "";
	}

	std::string Paths::ReadProjectName(const fs::path& projectFile)
	{
		std::string text;
		ProjectSettings project;
		return ReadFile(projectFile, text).empty() && ReadProject(text, project).empty() ? project.Name : "";
	}

	fs::path Paths::ReadGameLibrary(const fs::path& pathsFile, const fs::path& projectFile)
	{
		json paths;
		if (!ReadObject(pathsFile, paths).empty())
			return {};
		const std::string project = ReadText(paths, "project"), library = ReadText(paths, "library");
		std::error_code error;
		if (library.empty() || !fs::equivalent(pathsFile.parent_path() / FromUtf8(project), projectFile, error))
			return {};
		return pathsFile.parent_path() / FromUtf8(library);
	}

	bool Paths::HasRoot(const std::string& path)
	{
		const fs::path clean = FromUtf8(path).lexically_normal();
		return !clean.empty() && (*clean.begin() == "resources" || *clean.begin() == "assets");
	}

	fs::path Paths::Resolve(const std::string& path)
	{
		// "assets/../../secret" becomes "../secret", which has no root
		const fs::path clean = FromUtf8(path).lexically_normal();
		if (clean.is_absolute())
			return clean;

		if (!HasRoot(path))
		{
			VP_CORE_ERROR("\"{}\" must begin with resources/ or assets/", path);
			return {};
		}

		VP_CORE_ASSERT(!s_Resources.empty(), "Paths::Init() must run first");
		const fs::path& root = *clean.begin() == "resources" ? s_Resources : s_Assets;
		if (root.empty())
			return {};  // No project is open (Chapter 72i)
		return (root / clean.lexically_relative(*clean.begin())).lexically_normal();
	}

	std::string Paths::Clean(const std::string& path)
	{
		const fs::path clean = FromUtf8(path).lexically_normal();
		if (!clean.is_absolute() && !HasRoot(path))
			return "";

		const std::u8string text = clean.generic_u8string();
		return std::string(text.begin(), text.end());
	}

	fs::path Paths::GetUserFile(const std::string& ending)
	{
		// Without a project there is no name for the folder
		fs::path folder = GetDataFolder();
		const std::string& name = s_UserFolder.empty() ? s_Project.GetUserFolder() : s_UserFolder;  // Chapters 67b and 73
		if (folder.empty() || name.empty())
			return {};

		std::error_code ignored;
		folder = folder / "VizPsyche" / FromUtf8(name);
		fs::create_directories(folder, ignored);
		return fs::is_directory(folder, ignored) ? folder / FromUtf8(ToUtf8(GetProgramFile().stem()) + ending) : fs::path();
	}

	std::string Paths::ToUtf8(const fs::path& path)
	{
		const std::u8string text = path.u8string();
		return std::string(text.begin(), text.end());
	}
}
