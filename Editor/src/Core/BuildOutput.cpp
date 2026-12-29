// Editor/src/Core/BuildOutput.cpp

#include "BuildOutput.h"

#include <algorithm>
#include <cstdlib>
#include <regex>

namespace Editor
{
	BuildLevel GetBuildLevel(const std::string& line)
	{
		const auto has = [&](const char* text) { return line.find(text) != std::string::npos; };
		if (has(": error") || has(": fatal error") || has("undefined reference to") || line.starts_with("CMake Error")) return BuildLevel::Error;
		if (has(": warning") || line.starts_with("CMake Warning")) return BuildLevel::Warning;
		return BuildLevel::Note;
	}

	std::optional<float> GetBuildProgress(const std::string& line)
	{
		if (!line.starts_with('[')) return {};
		char* end = nullptr;
		const float done = std::strtof(line.c_str() + 1, &end);  // Also skips the spaces before the number
		if (*end == '%') return std::min(done / 100.0f, 1.0f);
		const float all = *end == '/' ? std::strtof(end + 1, &end) : 0.0f;
		if (all <= 0.0f || *end != ']') return {};
		return std::min(done / all, 1.0f);
	}

	std::optional<CodePlace> FindCodePlace(const std::string& line)
	{
		// The name of the file ends with letters, or the time "12:30:05" would be a place too
		static const std::regex s_Places[] = {
			std::regex(R"(^CMake \w+ at (.+?):(\d+) )"),
			std::regex(R"(^\s*(?:In file included from |from )?((?:[A-Za-z]:)?[^:(]+\.[A-Za-z]\w*):(\d+))"),
			std::regex(R"(^\s*((?:[A-Za-z]:)?[^:(]+\.[A-Za-z]\w*)\((\d+)(?:,\d+)?\))"),
		};
		std::smatch found;
		for (const std::regex& place : s_Places)
			if (std::regex_search(line, found, place)) return CodePlace{ found[1], std::atoi(found[2].str().c_str()) };
		return {};
	}
}
