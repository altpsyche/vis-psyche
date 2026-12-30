// Editor/src/Core/AssetUsers.h
// Chapter 72d: Changing Files — which files name an asset, also in the code of the game.
// Chapter 73b: Editing Actions — ListCode is public.
// Chapter 73c: Export — the list of files that always go along is a user too.

#pragma once

#include "AssetFiles.h"
#include "AssetList.h"

#include <functional>
#include <future>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Editor
{
	struct CodeLine
	{
		std::string File;  // Such as "src/Game.cpp"
		int Line = 0;

		bool operator==(const CodeLine&) const = default;
	};

	/** The C++ files of the project: next to the project file and below. */
	std::vector<std::filesystem::path> ListCode();

	/** The other direction of AssetFiles. */
	struct ProjectUses
	{
		// By the name that somebody has written. There may be no such file
		std::map<std::string, std::set<std::string>> Users;
		std::map<std::string, std::vector<CodeLine>> Code;

		/** Scenes, prefabs, materials, models and the project file. For a folder, those outside that name something inside. */
		std::set<std::string> GetUsers(const std::string& path) const;
		std::vector<CodeLine> GetCode(const std::string& path) const;

		bool operator==(const ProjectUses&) const = default;
	};

	/** Files that nobody names. Never a scene, because the player can open it by hand. */
	std::vector<std::string> FindUnused(const ProjectFiles& files, const ProjectUses& uses);

	/** Names of assets that have no file. */
	std::vector<std::string> FindMissing(const ProjectFiles& files, const ProjectUses& uses);

	/** Reads each file only when it has changed. Only for one thread at a time. */
	class UserSearch
	{
	public:
		/** @param unsaved Texts that are not in their file yet, by its path */
		ProjectUses Look(const ProjectFiles& files, const std::map<std::string, std::string>& unsaved);

	private:
		AssetFiles m_Files;

		struct Code
		{
			std::filesystem::file_time_type Time;
			std::vector<std::pair<std::string, int>> Names;  // With the line
		};
		std::map<std::filesystem::path, Code> m_Code;
	};

	/** Searches again and again, in a thread of its own. */
	class UsersWatch
	{
	public:
		/**
		 * Once per frame while somebody is interested.
		 * @param getUnsaved Runs only when a new search begins
		 * @return True if the answer is another one now
		 */
		bool Update(double time, const ProjectFiles& files, const std::function<std::map<std::string, std::string>()>& getUnsaved);

		const ProjectUses& Get() const { return m_Uses; }

	private:
		ProjectUses m_Uses;
		double m_NextSearch = 0.0;
		UserSearch m_Search;                // Belongs to the thread
		std::future<ProjectUses> m_Result;  // Its destructor waits for the thread, so it comes last
	};
}
