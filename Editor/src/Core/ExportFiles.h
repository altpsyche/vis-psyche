// Editor/src/Core/ExportFiles.h
// Chapter 73c: Export — which files of the project a finished game needs, and why.
// Chapter 73d: Pack Files — a name with another spelling counts as missing.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	/** In the project file, so everybody who works on the project has them. */
	struct ExportSettings
	{
		std::string Program;              // Its name, without .exe. Empty: the name of the project without spaces
		std::vector<std::string> Always;  // Files and folders that nobody names, such as "assets/music"

		std::string GetProgram() const;

		bool operator==(const ExportSettings&) const = default;
	};

	ExportSettings ReadExportSettings();
	void WriteExportSettings(ExportSettings settings);

	struct ExportFile
	{
		std::string Path;    // Such as "assets/duck.png"
		std::string Reason;  // Who names it
		std::uintmax_t Size = 0;
		bool IsMissing = false;  // Somebody names it, but it is not there

		bool operator==(const ExportFile&) const = default;
	};

	/**
	 * Begins with the first scene, the icon, the keys, the code and the list Always, and follows every name.
	 * Can run in any thread, if nobody opens another project in the meantime.
	 */
	std::vector<ExportFile> ListExport(const std::vector<std::string>& always);

	/** The license files in the folders of these assets, and in those above. */
	std::vector<std::filesystem::path> FindLicenses(const std::vector<ExportFile>& files);
}
