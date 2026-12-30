// Editor/src/Core/AssetUsers.cpp

#include "AssetUsers.h"
#include "ExportFiles.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static bool IsInside(const std::string& path, const std::string& folder)
	{
		return path == folder || path.starts_with(folder + "/");
	}

	std::set<std::string> ProjectUses::GetUsers(const std::string& path) const
	{
		std::set<std::string> users;
		for (const auto& [name, all] : Users)
		{
			if (!IsInside(name, path)) continue;
			for (const std::string& user : all)
				if (!IsInside(user, path)) users.insert(user);
		}
		return users;
	}

	std::vector<CodeLine> ProjectUses::GetCode(const std::string& path) const
	{
		std::vector<CodeLine> lines;
		for (const auto& [name, all] : Code)
			if (IsInside(name, path)) lines.insert(lines.end(), all.begin(), all.end());
		return lines;
	}

	std::vector<std::string> FindUnused(const ProjectFiles& files, const ProjectUses& uses)
	{
		std::vector<std::string> unused;
		for (const std::string& file : files.Files)
		{
			const AssetKind kind = GetAssetKind(file);
			if (kind == AssetKind::Scene || kind == AssetKind::Other) continue;
			if (!uses.Users.contains(file) && !uses.Code.contains(file)) unused.push_back(file);
		}
		return unused;
	}

	std::vector<std::string> FindMissing(const ProjectFiles& files, const ProjectUses& uses)
	{
		std::vector<std::string> missing;
		for (const auto& [name, users] : uses.Users)
		{
			if (!name.starts_with("assets/") || GetAssetKind(name) == AssetKind::Other) continue;
			if (!std::binary_search(files.Files.begin(), files.Files.end(), name)) missing.push_back(name);
		}
		return missing;
	}

	// Next to the project file and below. Not the assets, and no folder that CMake has filled
	std::vector<fs::path> ListCode()
	{
		std::vector<fs::path> files;
		const fs::path assets = Paths::Resolve("assets");
		std::error_code error;
		for (fs::recursive_directory_iterator i(Paths::GetProjectFile().parent_path(), fs::directory_options::skip_permission_denied, error), end; !error && i != end; i.increment(error))
		{
			std::error_code unknown;
			const fs::path& path = i->path();
			if (i->is_directory(unknown))
			{
				if (Paths::ToUtf8(path.filename()).starts_with(".") || fs::equivalent(path, assets, unknown) || fs::exists(path / "CMakeCache.txt", unknown))
					i.disable_recursion_pending();
			}
			else if (path.extension() == ".cpp" || path.extension() == ".h")
				files.push_back(path);
		}
		return files;
	}

	// Line by line. In C++, a single " can stand anywhere, such as in a comment
	static std::vector<std::pair<std::string, int>> ReadCode(const fs::path& file)
	{
		std::vector<std::pair<std::string, int>> names;
		std::ifstream stream(file);
		int number = 0;
		for (std::string line; std::getline(stream, line);)
		{
			number++;
			if (line.find("\"assets/") == std::string::npos) continue;
			for (const std::string& name : FindNames(line)) names.emplace_back(name, number);
		}
		return names;
	}

	ProjectUses UserSearch::Look(const ProjectFiles& files, const std::map<std::string, std::string>& unsaved)
	{
		ProjectUses uses;
		const auto add = [&](const std::string& user, const std::vector<std::string>& names)
		{
			for (const std::string& name : names)
				if (name != user) uses.Users[name].insert(user);
		};
		for (const std::string& file : files.Files)
			if (HasNames(file)) add(file, m_Files.GetUses(file));
		for (const auto& [user, text] : unsaved) add(user, FindNames(text));
		for (const std::string& path : { Paths::GetStartScene(), Paths::GetProject().Icon })  // Chapter 73
			if (!path.empty()) add(Paths::ToUtf8(Paths::GetProjectFile().filename()), { Paths::Clean(path) });
		for (const std::string& path : ReadExportSettings().Always)  // Chapter 73c
			add(Paths::ToUtf8(Paths::GetProjectFile().filename()), { path });

		for (const fs::path& file : ListCode())
		{
			std::error_code error;
			const auto time = fs::last_write_time(file, error);
			const auto [known, isNew] = m_Code.try_emplace(file);
			if (isNew || known->second.Time != time) known->second = { time, ReadCode(file) };
			const std::u8string name = file.lexically_relative(Paths::GetProjectFile().parent_path()).generic_u8string();
			for (const auto& [asset, line] : known->second.Names) uses.Code[asset].push_back({ std::string(name.begin(), name.end()), line });
		}
		return uses;
	}

	bool UsersWatch::Update(double time, const ProjectFiles& files, const std::function<std::map<std::string, std::string>()>& getUnsaved)
	{
		if (!m_Result.valid())
		{
			if (time >= m_NextSearch)
				m_Result = std::async(std::launch::async, [this, files, unsaved = getUnsaved()] { return m_Search.Look(files, unsaved); });
			return false;
		}
		if (m_Result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
		ProjectUses uses = m_Result.get();
		m_NextSearch = time + 1.0;
		if (uses == m_Uses) return false;
		m_Uses = std::move(uses);
		return true;
	}
}
