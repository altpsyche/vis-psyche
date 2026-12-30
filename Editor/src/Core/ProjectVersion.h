// Editor/src/Core/ProjectVersion.h
// Chapter 73e: Versions and Tools — for which engine a project was made, and the way to ours.

#pragma once

#include <filesystem>
#include <string>

namespace Editor
{
	enum class VersionFit { Same, Older, Newer };

	/** The version of this engine as projects name it: "0.1" for 0.1.0, because the last number changes nothing for them. */
	std::string GetEngineVersion();

	/**
	 * @param project The entry of a project file. Empty: older than all others
	 * @param engine Such as "0.1"
	 */
	VersionFit CompareVersions(const std::string& project, const std::string& engine);

	/** The entry in a project file. Empty if it has none. */
	std::string ReadProjectVersion(const std::filesystem::path& projectFile);

	/**
	 * Writes our version into the project file. Before Chapter 73e, CMakeLists.txt had a version too, and ours would not fit:
	 * it goes, and the old CMakeLists.txt is in the trash.
	 * @return What went wrong, or an empty text
	 */
	std::string UpdateProject(const std::filesystem::path& projectFile);
}
