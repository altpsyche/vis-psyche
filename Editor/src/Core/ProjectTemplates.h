// Editor/src/Core/ProjectTemplates.h
// Chapter 72i: Creating and Opening Projects — folders with files that a new project begins with.

#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	struct ProjectTemplate
	{
		std::string Name;         // Of its folder
		std::string Description;  // The text of its file "template.txt", which is not copied
		std::filesystem::path Folder;
	};

	/** @param folders Such as the ones of the engine and of the user. One that does not exist has no templates */
	std::vector<ProjectTemplate> ListTemplates(const std::vector<std::filesystem::path>& folders);

	/** A name for CMake and C++: "My 2nd Game" gives "My2ndGame". */
	std::string GetCodeName(const std::string& name);

	/** @param folder The new one, for the project alone. @return What is wrong, or an empty text */
	std::string CheckNewProject(const std::string& name, const std::filesystem::path& folder);

	/**
	 * Copies the files. In their names and in their text, @NAME@ becomes the name of the project, and @CODE@ the one for the code.
	 * @return What went wrong, or an empty text. Then nothing is left of the new project
	 */
	std::string MakeProject(const ProjectTemplate& source, const std::string& name, const std::filesystem::path& folder);
}
