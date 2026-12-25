// VizEngine/src/VizEngine/EntryPoint.h
// Chapter 4: DLL Architecture — main() entry point that calls CreateApplication().
// Chapter 5: Logging System — initializes the loggers.
// Chapter 23: Engine and Game Loop — hands the application to Engine::Run().
// Chapter 54: Debug and Release Builds — log file, exit code.

#pragma once

#include "Engine.h"
#include "Application.h"  // For CreateApplication declaration

int main()
{
	VizEngine::Log::Init("VizPsyche.log");

	VizEngine::EngineConfig config;
	auto app = VizEngine::CreateApplication(config);
	const bool success = VizEngine::Engine::Get().Run(std::move(app), config);

	return success ? 0 : 1;  // Scripts see a failure only here
}
