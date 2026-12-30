// Editor/src/Core/GameBuild.h
// Chapter 72j: Building the Code — runs CMake and the compiler for the open project, while the editor goes on.
// Chapter 73c: Export — another folder for another build, and what the engine was built as.
// Chapter 73e: Versions and Tools — the arguments and the options without a project, for the start screen.

#pragma once

#include "BuildOutput.h"
#include "Programs.h"

#include <VizEngine/Core/FieldFile.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <future>
#include <set>
#include <string>
#include <vector>

namespace Editor
{
	struct BuildOptions
	{
		bool AtOpening = true;
		bool WhenSaved = true;  // Another program has written a source file
		int Type = 2;
		std::string Compiler;   // Empty: see GetUsualCompiler()
		std::string Arguments;  // More of them, for CMake
		bool ShowConsole = true;  // After a mistake
		std::string CodeEditor;   // See OpenCode()
	};

	enum class BuildState { None, Working, Done, Failed };

	/** The folder that find_package(VizPsyche) needs: the one of the installed engine, or the build folder. Empty without one. */
	std::filesystem::path FindPackage(const std::filesystem::path& program);

	/** The engine refuses the games of other kinds of compilers (Chapter 68). Empty: the one that CMake takes. */
	std::string GetUsualCompiler();

	/** Does its CMakeLists.txt make a game from the package of the engine? @param folder The one of the project file */
	bool HasGameCode(const std::filesystem::path& folder);

	/** A number that is different after somebody has saved, added or deleted a source file. Can run in any thread. */
	uint64_t GetCodeStamp(const std::filesystem::path& folder);

	/** "Release" for example: how the engine of this editor was built (Chapter 73c). */
	std::string GetEngineType();

	// ----- Chapter 73e -----

	/** What CMake needs to prepare a build. @param build The folder for it. @param package See FindPackage() */
	std::vector<std::string> GetCMakeArguments(const std::filesystem::path& project, const std::filesystem::path& build, const std::filesystem::path& package, const BuildOptions& options);

	/** The group "Code" in the preferences. */
	void DescribeBuildOptions(VizEngine::FieldFile& file, BuildOptions& options);

	class GameBuild
	{
	public:
		BuildOptions Options;

		std::function<void()> OnStart;
		std::function<void(BuildLevel level, const std::string& line)> OnLine;
		std::function<void()> OnEnd;

		/** @param projectFile Of the open project. @param package See FindPackage(). @param folder For the build, seen from the project */
		GameBuild(const std::filesystem::path& projectFile, std::filesystem::path package, const std::filesystem::path& folder = "build/editor");

		/** Is there something to build? */
		bool IsPossible() const { return m_IsPossible; }

		/** Only what has changed. If it is working already, another build follows. */
		void Start();
		/** Everything, from an empty folder. */
		void StartAgain();
		void Stop();

		/** In each frame. @param now Seconds, of a clock that never stops */
		void Update(double now);

		BuildState GetState() const { return m_State; }
		bool IsWorking() const { return m_State == BuildState::Working; }
		float GetProgress() const { return m_Progress; }
		size_t CountMistakes() const { return m_Mistakes.size(); }
		size_t CountWarnings() const { return m_Warnings.size(); }

		/** The library that the build has made. Empty if there is none, or if it is not complete. */
		std::filesystem::path FindLibrary() const;

		/** The compiler can name a file from its own folder. @return The complete path, or an empty one */
		std::filesystem::path FindFile(const std::string& name) const;

	private:
		std::string GetType() const;
		std::vector<std::string> GetArguments() const;  // For CMake
		void Run(const std::vector<std::string>& command);
		void TakeOutput();
		void TakeLine(std::string line);
		void GoOn();
		void End(BuildState state);
		void LookForChanges(double now);

		std::filesystem::path m_ProjectFile;
		std::filesystem::path m_Project;  // Its folder
		std::filesystem::path m_Folder;   // For the build
		std::filesystem::path m_Package;
		bool m_IsPossible = false;

		BuildState m_State = BuildState::None;
		bool m_IsConfiguring = false;  // CMake writes the build files. The compiler comes next
		float m_Progress = 0.0f;
		bool m_WantsAnother = false;   // After this one
		std::string m_Rest;            // The beginning of a line that is not complete yet
		std::set<std::string> m_Mistakes;  // Visual Studio writes each of them twice
		std::set<std::string> m_Warnings;

		// Source files
		uint64_t m_Built = 0;  // The stamp when the last build has begun, or in the first look
		uint64_t m_Seen = 0;   // In the last look
		double m_NextLook = 0.0;

		Process m_Process;
		std::future<uint64_t> m_Look;  // Its destructor waits for the thread, so it comes last
	};
}
