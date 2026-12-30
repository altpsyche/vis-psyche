// Editor/src/Core/FileChanges.cpp

#include "FileChanges.h"
#include "AssetList.h"
#include "NamedFiles.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <set>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static bool Exists(const std::string& path)
	{
		std::error_code error;
		return fs::exists(fs::symlink_status(Paths::Resolve(path), error));
	}

	static std::string ReadText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	// First under another name: if this fails halfway, the old one is still there (Chapter 55b)
	bool WriteText(const fs::path& file, const std::string& text)
	{
		fs::path temporary = file;
		temporary += ".tmp";
		std::ofstream stream(temporary, std::ios::binary);
		stream << text;
		stream.close();
		std::error_code error;
		if (stream) fs::rename(temporary, file, error);
		if (stream && !error) return true;
		fs::remove(temporary, error);
		return false;
	}

	std::string CheckFileName(const std::string& name)
	{
		if (name.empty()) return "Give it a name";
		if (name.size() > 100) return "The name is too long";
		const auto isBad = [](char c) { return static_cast<unsigned char>(c) < 32 || std::string("/\\:*?\"<>|").find(c) != std::string::npos; };
		if (std::any_of(name.begin(), name.end(), isBad)) return "None of these: / \\ : * ? \" < > |";
		if (name.front() == '.' || name.front() == ' ' || name.back() == '.' || name.back() == ' ') return "No point or space at the beginning or the end";
		if (IsDeviceName(name.substr(0, name.find('.')))) return "Windows does not allow this name";
		return "";
	}

	std::string FindFreeName(const std::string& path)
	{
		if (!Exists(path)) return path;
		const size_t slash = path.rfind('/'), point = path.rfind('.');
		const size_t end = point != std::string::npos && point > slash ? point : path.size();
		for (int i = 2;; i++)
			if (const std::string other = path.substr(0, end) + "_" + std::to_string(i) + path.substr(end); !Exists(other)) return other;
	}

	static std::string CheckMove(const NewNames& names)
	{
		std::set<std::string> targets;
		for (const auto& [from, to] : names)
		{
			const std::string name = to.substr(to.rfind('/') + 1);
			if (!Exists(from)) return from + " is not there any more";
			if (!Exists(GetFolder(to))) return "There is no folder " + GetFolder(to);
			if (to.starts_with(from + "/")) return "A folder cannot be inside of itself";
			// "Brick" and "brick" are the same file on Windows, and that change is allowed
			std::error_code error;
			if (Exists(to) && !fs::equivalent(Paths::Resolve(from), Paths::Resolve(to), error))
				return GetFolder(to) + " already has a file with the name " + name;
			if (!targets.insert(to).second) return "Two of the files have the name " + name;
		}
		return "";
	}

	FileChange PlanChange(const NewNames& names, bool isMove)
	{
		FileChange change{ names, isMove, "", {} };
		if (isMove && !(change.Fault = CheckMove(names)).empty()) return change;

		const auto add = [&](const std::string& user, const fs::path& file, const fs::path& later, const std::string& text, const std::string& other)
		{
			if (other == text) return;
			change.Texts.push_back({ user, later, other });
			if (!std::ofstream(file, std::ios::binary | std::ios::app)) change.Fault = user + " cannot be written";  // Opening it does not change it
		};
		AssetFiles files;
		for (const std::string& path : ListProject().Files)
		{
			const bool isModel = GetAssetKind(path) == AssetKind::Model;
			if (!HasNames(path) || (isModel && files.GetUses(path).empty())) continue;  // Most .glb files are large, and name nothing
			const fs::path file = Paths::Resolve(path);
			const std::string text = ReadText(file);
			const std::string other = isModel ? ReplaceNamesInModel(text, path, names, isMove) : ReplaceNames(text, names);
			add(path, file, isMove ? Paths::Resolve(GetNewName(path, names)) : file, text, other);
		}
		// The first scene of the project, and its icon (Chapter 73)
		const fs::path& project = Paths::GetProjectFile();
		const std::string text = ReadText(project);
		add(Paths::ToUtf8(project.filename()), project, project, text, ReplaceNames(text, names));

		// A prefab cannot contain itself. That could happen if B takes the place of A, but contains somebody who contains A
		if (!isMove)
		{
			for (const auto& [from, to] : names)
			{
				const std::vector<std::string> behind = files.Look(to).Files;
				for (const FileChange::Text& each : change.Texts)
					if (std::find(behind.begin(), behind.end(), each.User) != behind.end()) change.Fault = to + " would contain itself";
			}
		}
		return change;
	}

	bool CarryOut(const FileChange& change, std::string& fault)
	{
		fault = change.Fault;
		if (!fault.empty()) return false;

		if (change.IsMove)
		{
			std::error_code error;
			std::vector<NewNames::const_iterator> done;
			for (auto i = change.Names.begin(); i != change.Names.end(); ++i)
			{
				fs::rename(Paths::Resolve(i->first), Paths::Resolve(i->second), error);
				if (error)
				{
					// All or nothing
					fault = i->first + " cannot be moved: " + error.message();
					for (const auto& each : done) fs::rename(Paths::Resolve(each->second), Paths::Resolve(each->first), error);
					return false;
				}
				done.push_back(i);
			}
		}
		for (const FileChange::Text& text : change.Texts)
			if (!WriteText(text.File, text.New)) fault += (fault.empty() ? "These files still have the old name inside:\n" : "\n") + text.User;
		VizEngine::ProjectSettings project = Paths::GetProject();  // Chapter 73
		for (std::string* path : { &project.StartScene, &project.Icon })
			if (!path->empty()) *path = GetNewName(*path, change.Names);
		Paths::SetProject(project);
		return true;
	}
}
