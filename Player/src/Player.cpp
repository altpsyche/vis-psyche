// Player/src/Player.cpp
// Chapter 66d: The Game as a Library — starts any game: Player MyGame.paths.json

#include <VizEngine.h>
#include <VizEngine/EntryPoint.h>  // main()

std::unique_ptr<VizEngine::Application> VizEngine::CreateApplication(VizEngine::EngineConfig& config)
{
	config.Title = Paths::GetProjectName();
	config.Width = 1280;
	config.Height = 720;
	return std::make_unique<Application>();  // Everything else comes from the library and the scene
}
