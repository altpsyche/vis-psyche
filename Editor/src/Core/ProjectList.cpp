// Editor/src/Core/ProjectList.cpp

#include "ProjectList.h"
#include "ProjectVersion.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <ctime>
#include <tuple>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static constexpr const char* s_Ending = ".vizproject";

	// A FieldFile knows lists of texts, but no lists of structs
	struct SavedProjects
	{
		std::vector<std::string> Files;
		std::vector<std::string> Names;   // In the same order
		std::vector<std::string> Opened;
		std::vector<std::string> Stars;   // Files
		std::vector<std::string> Accepted;  // In the order of the files (Chapter 73e)
	};

	static void Describe(VizEngine::FieldFile& file, SavedProjects& saved, ProjectOptions& options)
	{
		file.AddGroup("Projects", saved)
			.Field("Files", &SavedProjects::Files)
			.Field("Names", &SavedProjects::Names)
			.Field("Opened", &SavedProjects::Opened)
			.Field("Stars", &SavedProjects::Stars)
			.Field("Accepted", &SavedProjects::Accepted);
		file.AddGroup("Options", options)
			.Choice("Order", &ProjectOptions::Order, { "Time", "Name", "Folder" })
			.Field("Open the Last One", &ProjectOptions::OpenLast)
			.Field("Folder", &ProjectOptions::Folder);
	}

	void ProjectList::Load()
	{
		SavedProjects saved;
		VizEngine::FieldFile file(m_File);
		Describe(file, saved, Options);
		file.Read();
		saved.Names.resize(saved.Files.size());
		saved.Opened.resize(saved.Files.size());
		saved.Accepted.resize(saved.Files.size());

		m_Projects.clear();
		for (size_t i = 0; i < saved.Files.size(); i++)
		{
			KnownProject& project = FindOrAdd(saved.Files[i]);
			if (project.IsMissing) project.Name = saved.Names[i];
			project.Opened = saved.Opened[i];
			project.Accepted = saved.Accepted[i];
			project.IsStarred = std::find(saved.Stars.begin(), saved.Stars.end(), saved.Files[i]) != saved.Stars.end();
		}
		Sort();
	}

	void ProjectList::Save()
	{
		Sort();
		SavedProjects saved;
		for (const KnownProject& project : m_Projects)
		{
			saved.Files.push_back(project.File);
			saved.Names.push_back(project.Name);
			saved.Opened.push_back(project.Opened);
			saved.Accepted.push_back(project.Accepted);
			if (project.IsStarred) saved.Stars.push_back(project.File);
		}
		VizEngine::FieldFile file(m_File);
		Describe(file, saved, Options);
		file.Save();
	}

	KnownProject& ProjectList::FindOrAdd(const std::string& file)
	{
		const auto found = std::find_if(m_Projects.begin(), m_Projects.end(), [&](const KnownProject& project) { return project.File == file; });
		if (found != m_Projects.end()) return *found;
		const std::string name = Paths::ReadProjectName(Paths::Resolve(file));
		return m_Projects.emplace_back(KnownProject{ file, name, "", false, name.empty(), "" });
	}

	void ProjectList::Sort()
	{
		std::sort(m_Projects.begin(), m_Projects.end(), [this](const KnownProject& a, const KnownProject& b)
		{
			if (a.IsStarred != b.IsStarred) return a.IsStarred;
			if (Options.Order == ProjectOptions::ByTime && a.Opened != b.Opened) return a.Opened > b.Opened;
			if (Options.Order == ProjectOptions::ByFolder) return a.File < b.File;
			return std::tie(a.Name, a.File) < std::tie(b.Name, b.File);
		});
	}

	void ProjectList::Add(const std::vector<std::string>& files)
	{
		Load();
		for (const std::string& file : files) FindOrAdd(file);
		Save();
	}

	void ProjectList::NoteOpened(const std::string& file)
	{
		Load();
		const std::time_t now = std::time(nullptr);
		char text[32] = "";
		std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", std::localtime(&now));
		FindOrAdd(file).Opened = text;
		Save();
	}

	void ProjectList::SwitchStar(const std::string& file)
	{
		Load();
		KnownProject& project = FindOrAdd(file);
		project.IsStarred = !project.IsStarred;
		Save();
	}

	// ----- Versions (Chapter 73e) -----

	void ProjectList::Accept(const std::string& file, const std::string& version)
	{
		Load();
		FindOrAdd(file).Accepted = version;
		Save();
	}

	bool ProjectList::NeedsAnswer(const std::string& file) const
	{
		const std::string version = ReadProjectVersion(Paths::Resolve(file));
		const VersionFit fit = CompareVersions(version, GetEngineVersion());
		if (fit != VersionFit::Newer) return fit == VersionFit::Older;
		return std::none_of(m_Projects.begin(), m_Projects.end(), [&](const KnownProject& project) { return project.File == file && project.Accepted == version; });
	}

	void ProjectList::Remove(const std::string& file)
	{
		Load();
		std::erase_if(m_Projects, [&](const KnownProject& project) { return project.File == file; });
		Save();
	}

	void ProjectList::RemoveMissing()
	{
		Load();
		std::erase_if(m_Projects, [](const KnownProject& project) { return project.IsMissing; });
		Save();
	}

	std::string ProjectList::GetLast() const
	{
		const KnownProject* last = nullptr;
		for (const KnownProject& project : m_Projects)
			if (!project.IsMissing && !project.Opened.empty() && (!last || project.Opened > last->Opened)) last = &project;
		return last ? last->File : "";
	}

	std::string FindProjectFile(const fs::path& path)
	{
		std::error_code error;
		fs::path found;
		if (fs::is_regular_file(path, error) && path.extension() == s_Ending)
			found = path;
		for (fs::directory_iterator i(path, error), end; !error && i != end; i.increment(error))
			if (i->path().extension() == s_Ending && (found.empty() || i->path() < found)) found = i->path();
		return found.empty() ? "" : Paths::Clean(Paths::ToUtf8(fs::absolute(found, error)));
	}

	std::vector<std::string> SearchProjects(const fs::path& folder, const std::atomic<bool>& isStopped)
	{
		std::vector<std::string> files;
		std::error_code error;
		fs::recursive_directory_iterator i(folder, fs::directory_options::skip_permission_denied, error);
		for (const fs::recursive_directory_iterator end; !error && i != end && !isStopped; i.increment(error))
		{
			// Nobody keeps a project in there, and these can have a hundred thousand files
			std::error_code unknown;
			const std::string name = Paths::ToUtf8(i->path().filename());
			if (i->is_directory(unknown))
			{
				if (name.starts_with('.') || name == "build" || name == "node_modules" || i.depth() >= 8) i.disable_recursion_pending();
			}
			else if (i->path().extension() == s_Ending && !Paths::ReadProjectName(i->path()).empty())
				files.push_back(Paths::Clean(Paths::ToUtf8(fs::absolute(i->path(), unknown))));
		}
		std::sort(files.begin(), files.end());
		return files;
	}
}
