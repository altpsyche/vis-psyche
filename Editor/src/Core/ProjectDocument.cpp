// Editor/src/Core/ProjectDocument.cpp

#include "ProjectDocument.h"
#include "FileChanges.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;
	using VizEngine::ProjectSettings;

	static std::string ReadText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), {});
	}

	ProjectDocument::ProjectDocument(fs::path file, TextHistory& history)
		: m_File(std::move(file)), m_History(history)
	{
		Read();
	}

	void ProjectDocument::Read()
	{
		m_Watch = {};  // Our own writing is no change from outside
		m_Watch.Add(m_File);
		const std::string text = ReadText(m_File);
		ProjectSettings project;
		if (!VizEngine::ReadProject(text, project).empty()) return;
		m_Text = text;
		Settings = m_Saved = project;
		Paths::SetProject(project);
	}

	bool ProjectDocument::Update()
	{
		if (!m_Watch.HasChanged()) return false;
		const std::string before = m_Text;
		Read();
		if (m_Text == before) return false;
		m_History.Clear();
		return true;
	}

	void ProjectDocument::TakeChange()
	{
		const std::string before = m_Text;
		Read();
		if (m_Text != before) m_History.Add(m_File, before, m_Text);
	}

	std::string ProjectDocument::Save()
	{
		if (!IsChanged()) return "";
		if (Settings.Name != m_Saved.Name)
		{
			// The folder of the player keeps its name, or all settings would be lost with the new version of the game
			if (Settings.UserFolder.empty()) Settings.UserFolder = m_Saved.Name;
			if (Settings.UserFolder == Settings.Name) Settings.UserFolder.clear();
		}

		std::string fault = CheckFileName(Settings.Name);
		if (fault.empty() && !Settings.UserFolder.empty()) fault = CheckFileName(Settings.UserFolder);
		if (!fault.empty())
		{
			Settings = m_Saved;
			return fault;
		}

		// Another program may have changed the file in this moment. Its other entries stay
		const std::string before = ReadText(m_File);
		const std::string after = VizEngine::WriteProject(before, Settings);
		if (!WriteText(m_File, after))
		{
			Settings = m_Saved;
			return Paths::ToUtf8(m_File.filename()) + " cannot be written";
		}
		if (before != m_Text) m_History.Clear();
		m_History.Add(m_File, before, after);
		Read();
		return "";
	}

	std::vector<std::string> FindSharedFolders(const std::string& own, const ProjectSettings& project, const std::vector<std::string>& files)
	{
		// On Windows, "Game" and "game" are one folder
		const auto toLower = [](std::string text)
		{
			std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return text;
		};
		std::vector<std::string> shared;
		for (const std::string& file : files)
		{
			ProjectSettings other;
			const fs::path path = Paths::Resolve(file);
			if (file == own || !VizEngine::ReadProject(ReadText(path), other).empty()) continue;
			if (toLower(other.GetUserFolder()) == toLower(project.GetUserFolder())) shared.push_back(other.Name + " (" + Paths::ToUtf8(path.parent_path()) + ")");
		}
		return shared;
	}
}
