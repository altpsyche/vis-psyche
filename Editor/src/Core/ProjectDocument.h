// Editor/src/Core/ProjectDocument.h
// Chapter 73: Project Settings — the file of the open project, while somebody changes it.
// Chapter 73c: Export — TakeChange added.

#pragma once

#include "TextHistory.h"

#include <VizEngine/Core/FileWatch.h>
#include <VizEngine/Core/ProjectSettings.h>

#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	/** Each change is in the file at once. */
	class ProjectDocument
	{
	public:
		VizEngine::ProjectSettings Settings;  // Change it, and call Save()

		ProjectDocument(std::filesystem::path file, TextHistory& history);

		/** @return What went wrong, or an empty text. Then the file and Paths have the new settings */
		std::string Save();

		/** After an undo, or after a change from outside. A file with a mistake changes nothing. */
		void Read();

		/** @return True if another program has changed the file. Then the settings are the new ones. Call it a few times per second */
		bool Update();

		/** After another part of the editor has written something into the file. Undo can take it back (Chapter 73c). */
		void TakeChange();

		bool IsChanged() const { return Settings != m_Saved; }

	private:
		std::filesystem::path m_File;
		VizEngine::FileWatch m_Watch;
		TextHistory& m_History;
		VizEngine::ProjectSettings m_Saved;
		std::string m_Text;
	};

	/**
	 * Projects that keep the settings of the player in the same folder.
	 * @param files Such as those of the list. The own one can be there too
	 * @return Their names, with their folders
	 */
	std::vector<std::string> FindSharedFolders(const std::string& own, const VizEngine::ProjectSettings& project, const std::vector<std::string>& files);
}
