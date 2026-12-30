// VizEngine/src/VizEngine/EntryPoint.h
// Chapter 4: DLL Architecture — main() entry point that calls CreateApplication().
// Chapter 5: Logging System — initializes the loggers.
// Chapter 23: Engine and Game Loop — hands the application to Engine::Run().
// Chapter 54: Debug and Release Builds — log file, exit code.
// Chapter 55: Projects and Paths — finds the folders before anything else.
// Chapter 66d: The Game as a Library — takes a paths file as argument. No longer a part of VizEngine.h.
// Chapter 73: Project Settings — the project file chooses the window.
// Chapter 73c: Export — a finished game does not wait for changes of its files.

#pragma once

#include <memory>
#include <utility>

#include "Engine.h"
#include "Application.h"  // For CreateApplication declaration
#include "Log.h"
#include "Core/Paths.h"

// Include this in one file of a program, and not in a game that is a library
#ifdef VP_PLATFORM_WINDOWS
int wmain(int argc, wchar_t** argv)  // In the char** of main(), some characters of a path would be lost
#else
int main(int argc, char** argv)
#endif
{
	// Without an argument, it is the paths file next to the program (Chapter 66d)
	std::filesystem::path pathsFile;
	if (argc > 1) pathsFile = argv[1];

	// The log file is in the user folder, so the folders come first and report their error afterwards
	const std::string pathError = VizEngine::Paths::Init(pathsFile);
	const std::filesystem::path logFile = VizEngine::Paths::GetUserFile(".log");
	VizEngine::Log::Init(logFile);
	if (!pathError.empty())
	{
		VP_CORE_CRITICAL("{}", pathError);
		if (pathsFile.empty())
			VP_CORE_INFO("To start a game, give its paths file: {} MyGame.paths.json", VizEngine::Paths::ToUtf8(argv[0]));
		return 1;
	}

	if (logFile.empty())
		VP_CORE_WARN("No user folder: the program cannot keep a log or the places of its windows");
	else
		VP_CORE_INFO("Log file: {}", VizEngine::Paths::ToUtf8(logFile));

	VizEngine::EngineConfig config = VizEngine::MakeConfig(VizEngine::Paths::GetProject());  // Chapter 73
	if (const std::string& kind = VizEngine::Paths::GetExport(); !kind.empty())  // Chapter 73c
	{
		config.HotReload = false;
		config.GraphicsDebug = kind == "Debug";
	}
	auto app = VizEngine::CreateApplication(config);
	const bool success = VizEngine::Engine::Get().Run(std::move(app), config);
	// No delete needed - unique_ptr ownership transferred to Engine

	return success ? 0 : 1;  // Scripts see a failure only here
}
