// VizEngine/src/VizEngine/EntryPoint.h
// Chapter 4: DLL Architecture — main() entry point that calls CreateApplication().
// Chapter 5: Logging System — initializes the loggers.
// Chapter 23: Engine and Game Loop — hands the application to Engine::Run().
// Chapter 54: Debug and Release Builds — log file, exit code.
// Chapter 55: Projects and Paths — finds the folders before anything else.

#pragma once

#include "Engine.h"
#include "Application.h"  // For CreateApplication declaration
#include "Core/Paths.h"

int main()
{
	// The log file is in the user folder, so the folders come first and report their error afterwards
	const std::string pathError = VizEngine::Paths::Init();
	const std::filesystem::path logFile = VizEngine::Paths::GetUserFile(".log");
	VizEngine::Log::Init(logFile);
	if (!pathError.empty())
	{
		VP_CORE_CRITICAL("{}", pathError);
		return 1;
	}

	if (logFile.empty())
		VP_CORE_WARN("No user folder: the program cannot keep a log or the places of its windows");
	else
		VP_CORE_INFO("Log file: {}", VizEngine::Paths::ToUtf8(logFile));

	VizEngine::EngineConfig config;
	auto app = VizEngine::CreateApplication(config);
	const bool success = VizEngine::Engine::Get().Run(std::move(app), config);

	return success ? 0 : 1;  // Scripts see a failure only here
}
