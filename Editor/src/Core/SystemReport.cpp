// Editor/src/Core/SystemReport.cpp

#include "SystemReport.h"
#include "GameBuild.h"

#include <VizEngine/Core/GameLibrary.h>

#include <algorithm>
#include <fstream>

#ifdef _WIN32
	#include <windows.h>
#endif

namespace Editor
{
	std::string GetSystemName()
	{
#ifdef _WIN32
		// GetVersionEx() answers "Windows 8" to a program that does not name newer ones in its manifest. This one tells the truth
		using GetVersionFunction = LONG(WINAPI*)(OSVERSIONINFOW*);
		OSVERSIONINFOW version = { sizeof(version) };
		const auto getVersion = reinterpret_cast<GetVersionFunction>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")));
		if (!getVersion || getVersion(&version) != 0) return "Windows";
		return "Windows " + std::to_string(version.dwMajorVersion) + "." + std::to_string(version.dwMinorVersion) + "." + std::to_string(version.dwBuildNumber);
#else
		std::ifstream stream("/etc/os-release");
		for (std::string line; std::getline(stream, line);)
		{
			if (!line.starts_with("PRETTY_NAME=")) continue;
			line = line.substr(line.find('=') + 1);
			std::erase(line, '"');
			return line;
		}
		return "Linux";
#endif
	}

	std::string GetSystemReport(const std::string& graphicsCard, const std::string& graphicsDriver)
	{
		return "VizPsyche Editor " VP_ENGINE_VERSION ", " + GetEngineType()
			+ "\nBuild: " VP_GAME_BUILD
			+ "\nSystem: " + GetSystemName()
			+ "\nGraphics card: " + graphicsCard
			+ "\nDriver: " + graphicsDriver + "\n";
	}

	std::vector<License> SplitLicenses(const std::string& text)
	{
		static const std::string s_Before = "========== ", s_After = " ==========";
		std::vector<License> licenses;
		for (size_t begin = 0; begin < text.size();)
		{
			const size_t end = std::min(text.find('\n', begin), text.size());
			std::string line = text.substr(begin, end - begin);
			while (line.ends_with('\r')) line.pop_back();
			begin = end + 1;
			if (line.size() > s_Before.size() + s_After.size() && line.starts_with(s_Before) && line.ends_with(s_After))
				licenses.push_back({ line.substr(s_Before.size(), line.size() - s_Before.size() - s_After.size()), "" });
			else if (!licenses.empty() && (!licenses.back().Text.empty() || !line.empty()))
				licenses.back().Text += line + "\n";
		}
		for (License& license : licenses)
			while (license.Text.ends_with("\n\n")) license.Text.pop_back();
		return licenses;
	}
}
