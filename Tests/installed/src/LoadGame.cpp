// Tests/installed/src/LoadGame.cpp
// Chapter 68: Loads the game from a paths file, as the player does, but without a window. The exit code says if it works.

#include <VizEngine/Game.h>

#include <iostream>

using namespace VizEngine;

static int Fail(const std::string& text)
{
	std::cerr << text << "\n";
	return 1;
}

int main(int, char** argv)
{
	Log::Init();
	const std::string error = Paths::Init(argv[1]);  // Fails if the package has no shaders
	if (!error.empty()) return Fail(error);

	SceneRuntime runtime;
	GameLibrary game{ runtime };
	if (!game.Load(Paths::GetGameLibrary())) return Fail("The game was not loaded");

	for (int i = 0; i < 10; i++)
	{
		runtime.SwitchBehaviours();
		runtime.Update(0.1f, 1.0f);
	}
	for (auto [entity, transform] : runtime.GetScene().GetRegistry().view<Transform>().each())
		return transform.Position.y == 2.0f ? 0 : Fail("The game has not done its work");
	return Fail("The game has no entity");
}
