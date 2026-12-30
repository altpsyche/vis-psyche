// Editor/src/Core/ProjectList.h
// Chapter 72i: Creating and Opening Projects — the projects that this computer knows.
// Chapter 73e: Versions and Tools — remembers who was opened although it is newer than the engine.

#pragma once

#include <VizEngine/Core/FieldFile.h>

#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	struct KnownProject
	{
		std::string File;    // Complete, with / on every system
		std::string Name;    // The last one that we have read, if the file is gone
		std::string Opened;  // Such as "2026-12-30 14:05", so the order of the text is the one of the time. Empty: never
		bool IsStarred = false;
		bool IsMissing = false;
		std::string Accepted;  // The user opens it although it was made for this version, which is newer than ours (Chapter 73e)
	};

	struct ProjectOptions
	{
		enum OrderChoice { ByTime, ByName, ByFolder };
		int Order = ByTime;
		bool OpenLast = false;  // At the start of the editor, instead of the list
		std::string Folder;     // For new projects. Empty: one in the home folder
	};

	/** One file in the folder of the user. Another editor can change it, so each change begins with reading it again. */
	class ProjectList
	{
	public:
		ProjectOptions Options;

		explicit ProjectList(std::filesystem::path file) : m_File(std::move(file)) {}

		void Load();
		void Save();  // After a change of the options

		/** Those with a star first, then in the order of the options. */
		const std::vector<KnownProject>& Get() const { return m_Projects; }

		void Add(const std::vector<std::string>& files);
		void NoteOpened(const std::string& file);
		void SwitchStar(const std::string& file);
		void Accept(const std::string& file, const std::string& version);  // Chapter 73e

		/** Does the user have to say yes before it can be opened with this engine? (Chapter 73e) */
		bool NeedsAnswer(const std::string& file) const;

		/** Only from the list. The files stay where they are. */
		void Remove(const std::string& file);
		void RemoveMissing();

		/** The last one that was open, if it is still there. */
		std::string GetLast() const;

	private:
		KnownProject& FindOrAdd(const std::string& file);
		void Sort();

		std::filesystem::path m_File;
		std::vector<KnownProject> m_Projects;
	};

	/** @param path A project file, or a folder that contains one. @return Complete. Empty if there is none */
	std::string FindProjectFile(const std::filesystem::path& path);

	/** All projects below a folder. Can run in any thread, and ends early if somebody sets the flag. */
	std::vector<std::string> SearchProjects(const std::filesystem::path& folder, const std::atomic<bool>& isStopped);
}
