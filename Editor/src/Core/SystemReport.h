// Editor/src/Core/SystemReport.h
// Chapter 73e: Versions and Tools — what somebody needs to know who looks for a mistake on another computer.

#pragma once

#include <string>
#include <vector>

namespace Editor
{
	/** Such as "Ubuntu 22.04.5 LTS" or "Windows 10.0.26100". */
	std::string GetSystemName();

	/** Some lines: engine, compiler, system, and what is given here. */
	std::string GetSystemReport(const std::string& graphicsCard, const std::string& graphicsDriver);

	struct License
	{
		std::string Name;
		std::string Text;
	};

	/** @param text The file resources/licenses.txt, with a line "========== GLFW ==========" before each license */
	std::vector<License> SplitLicenses(const std::string& text);
}
