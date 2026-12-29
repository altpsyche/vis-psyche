// VizEngine/src/VizEngine/Core/Paths.cpp

#include "Paths.h"
#include "VizEngine/Log.h"

#include "json.hpp"  // Comes with tinygltf

#include <cstdlib>
#include <fstream>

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
	std::string Paths::s_ProjectName;
	std::string Paths::s_StartScene;
	fs::path Paths::s_GameLibrary;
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


	// The name of a project becomes the name of a folder
	static bool IsFolderName(const std::string& name)
	{
		if (name.empty() || name.find_first_of("/\\:*?\"<>|") != std::string::npos)
			return false;

		// Also refuses "." and "..", which are other folders
		const auto isBad = [](char c) { return c == '.' || c == ' '; };
		return !isBad(name.front()) && !isBad(name.back());
	}

	// Empty if the entry is missing or is not a text
	static std::string ReadText(const json& object, const char* key)
	{
		const auto entry = object.find(key);
		return entry != object.end() && entry->is_string() ? entry->get<std::string>() : "";
	}

	// Fills the object, or returns what is wrong with the file
	static std::string ReadObject(const fs::path& file, json& object)
	{
		std::error_code ignored;
		if (!fs::is_regular_file(file, ignored))  // Opening a folder can throw later
			return "There is no file " + Paths::ToUtf8(file);

		std::ifstream stream(file);
		object = json::parse(stream, nullptr, false);  // false: no exception, the result is not an object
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
		return "";
	}

	std::string Paths::OpenProject(const fs::path& projectFile, const fs::path& resources)
	{
		s_Resources = resources;
		s_Assets = s_ProjectFile = s_GameLibrary = fs::path();
		s_ProjectName = s_StartScene = "";

		std::error_code ignored;
		if (!fs::is_directory(s_Resources / "shaders", ignored))
			return "No shaders of the engine in " + ToUtf8(s_Resources);
		if (projectFile.empty())
			return "";

		// The project file: its name, its assets and its first scene
		json project;
		const std::string error = ReadObject(projectFile, project);
		if (!error.empty())
			return error;
		const std::string name = ReadText(project, "name");
		if (!IsFolderName(name))
			return "\"" + name + "\" cannot be the name of a project, see " + ToUtf8(projectFile);
		s_ProjectName = name;
		s_ProjectFile = fs::absolute(projectFile).lexically_normal();  // Chapter 72d
		s_Assets = s_ProjectFile.parent_path() / FromUtf8(ReadText(project, "assets"));
		s_StartScene = ReadText(project, "startScene");  // Chapter 65

		return "";
	}

	std::string Paths::ReadProjectName(const fs::path& projectFile)
	{
		json project;
		if (!ReadObject(projectFile, project).empty())
			return "";
		const std::string name = ReadText(project, "name");
		return IsFolderName(name) ? name : "";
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
		const std::string& name = s_UserFolder.empty() ? s_ProjectName : s_UserFolder;  // Chapter 67b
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
