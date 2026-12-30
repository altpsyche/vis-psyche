// Player/src/Player.cpp
// Chapter 66d: The Game as a Library — starts any game: Player MyGame.paths.json
// Chapter 73: Project Settings — title and size come from the project file.

#include <VizEngine.h>
#include <VizEngine/EntryPoint.h>  // main()

std::unique_ptr<VizEngine::Application> VizEngine::CreateApplication(VizEngine::EngineConfig&)
{
	return std::make_unique<Application>();  // Everything else comes from the library and the scene
}
