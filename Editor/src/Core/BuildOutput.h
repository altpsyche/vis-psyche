// Editor/src/Core/BuildOutput.h
// Chapter 72j: Building the Code — understands what CMake, Ninja, Make and the compilers write.

#pragma once

#include <optional>
#include <string>

namespace Editor
{
	enum class BuildLevel { Note, Warning, Error };

	/** The messages have to be in English. */
	BuildLevel GetBuildLevel(const std::string& line);

	/** From 0 to 1, for a line that begins with "[ 50%]" or "[3/6]". */
	std::optional<float> GetBuildProgress(const std::string& line);

	struct CodePlace
	{
		std::string File;  // As it is in the line
		int Line = 1;
	};

	/** GCC and Clang: "a.cpp:12:5: error: ...". Visual Studio: "a.cpp(12,5): error ...". CMake: "CMake Error at a.txt:3 (...)". */
	std::optional<CodePlace> FindCodePlace(const std::string& line);
}
