// Editor/src/Core/ToolCheck.cpp

#include "ToolCheck.h"
#include "FileChanges.h"

#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Paths;

	static constexpr const char* s_Project = R"(cmake_minimum_required(VERSION 3.21)
project(ToolCheck LANGUAGES CXX)
find_package(VizPsyche REQUIRED)
string(REPLACE "GNU" "GCC" compiler ${CMAKE_CXX_COMPILER_ID})
message(STATUS "TOOLS CMake ${CMAKE_VERSION}, ${compiler} ${CMAKE_CXX_COMPILER_VERSION}")
)";
	static constexpr const char* s_Ready = "-- TOOLS ";

	// CMake divides long messages into lines, and never at the same place
	static std::string JoinLines(const std::string& text)
	{
		std::string joined;
		for (const char c : text)
		{
			const bool isSpace = std::isspace(static_cast<unsigned char>(c)) != 0;
			if (!isSpace) joined += c;
			else if (!joined.empty() && joined.back() != ' ') joined += ' ';
		}
		return joined;
	}

	ToolReport ReadToolReport(int exitCode, const std::string& output)
	{
		const std::string text = JoinLines(output);
		const auto hasOne = [&](std::initializer_list<const char*> parts)
		{
			return std::any_of(parts.begin(), parts.end(), [&](const char* part) { return text.find(part) != std::string::npos; });
		};

		if (const size_t place = output.find(s_Ready); exitCode == 0 && place != std::string::npos)
		{
			const size_t begin = place + std::string(s_Ready).size();
			std::string tools = output.substr(begin, output.find('\n', begin) - begin);
			while (tools.ends_with('\r')) tools.pop_back();
			return { ToolState::Ready, tools, output };
		}
		if (hasOne({ "or higher is required. You are running version" }))
			return { ToolState::OldCMake, "CMake is too old. It has to be 3.21 or newer", output };
		if (const size_t place = text.find("This engine needs a game from the compiler"); place != std::string::npos)
			return { ToolState::OtherCompiler, text.substr(place, text.find(" Choose another one", place) - place), output };
		// No compiler, no Visual Studio, or nothing that calls the compiler
		if (hasOne({ "CMAKE_CXX_COMPILER could be found", "is not a full path", "was not found in the PATH", "could not find any instance of Visual Studio",
			"CMAKE_CXX_COMPILER not set", "unable to find a build program", "CMAKE_MAKE_PROGRAM is not set", "nmake" }))
			return { ToolState::NoCompiler, "There is no compiler for C++", output };
		return { ToolState::Failed, "CMake cannot prepare a game", output };
	}

	std::string GetInstallCommand(const std::string& system)
	{
		// ID=linuxmint, and ID_LIKE="ubuntu debian": what a system is made from has the same command
		std::string names;
		for (size_t begin = 0; begin < system.size();)
		{
			const size_t end = std::min(system.find('\n', begin), system.size());
			const std::string line = system.substr(begin, end - begin);
			if (line.starts_with("ID=") || line.starts_with("ID_LIKE=")) names += " " + line.substr(line.find('=') + 1);
			begin = end + 1;
		}
		std::replace(names.begin(), names.end(), '"', ' ');
		names += ' ';
		const auto isOne = [&](const char* name) { return names.find(" " + std::string(name) + " ") != std::string::npos; };

		if (isOne("debian") || isOne("ubuntu")) return "sudo apt install cmake make g++";
		if (isOne("fedora") || isOne("rhel")) return "sudo dnf install cmake make gcc-c++";
		if (isOne("arch")) return "sudo pacman -S cmake make gcc";
		if (isOne("suse") || isOne("opensuse")) return "sudo zypper install cmake make gcc-c++";
		return "";
	}

	void ToolCheck::Start(const BuildOptions& options)
	{
		if (m_Package.empty()) return;  // Then nothing can be built, whatever is installed
		m_Process.Stop();
		m_Report = { ToolState::Checking, "", "" };

		// From an empty folder, because CMake keeps what it has found once, and the compiler can be another one now
		std::error_code error;
		fs::remove_all(m_Folder / "build", error);
		fs::create_directories(m_Folder, error);
		if (!WriteText(m_Folder / "CMakeLists.txt", s_Project))
		{
			m_Report = { ToolState::Failed, Paths::ToUtf8(m_Folder) + " cannot be written", "" };
			return;
		}
		std::vector<std::string> command = GetCMakeArguments(m_Folder, m_Folder / "build", m_Package, options);
		command.insert(command.begin(), FindCMake());
		if (!m_Process.Start(command, { { "LC_ALL", "C.UTF-8" }, { "VSLANG", "1033" } }))  // ReadToolReport() only knows English
			m_Report = { ToolState::NoCMake, "CMake is missing", "" };
	}

	void ToolCheck::Update()
	{
		if (!IsWorking()) return;
		m_Report.Output += m_Process.Read();
		if (!m_Process.IsRunning()) m_Report = ReadToolReport(m_Process.GetExitCode(), std::string(m_Report.Output));
	}
}
