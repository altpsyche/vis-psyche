// VizEngine/src/VizEngine/Core/GameLibrary.h
// Chapter 66d: The Game as a Library — loads the code of a game, and unloads it without a trace.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/SceneRuntime.h"
#include <cstddef>
#include <filesystem>

// Engine and game only fit together if all of this is the same: the size of a std::string or of a Scene depends on it
#if defined(__clang__)
	#define VP_COMPILER __VERSION__  // Contains the word Clang
#elif defined(__GNUC__)
	#define VP_COMPILER "GCC " __VERSION__
#else
	#define VP_TEXT_OF(value) #value
	#define VP_TEXT(value) VP_TEXT_OF(value)
	#define VP_COMPILER "MSVC " VP_TEXT(_MSC_FULL_VER)
#endif
#ifdef VP_DEBUG_BUILD
	#define VP_GAME_BUILD "engine " VP_ENGINE_VERSION ", " VP_COMPILER ", Debug"
#else
	#define VP_GAME_BUILD "engine " VP_ENGINE_VERSION ", " VP_COMPILER ", Release"
#endif

// Not VizEngine_API: that one says "import" in a game on Windows
#ifdef VP_PLATFORM_WINDOWS
	#define VP_GAME_EXPORT __declspec(dllexport)
#else
	#define VP_GAME_EXPORT __attribute__((visibility("default")))
#endif

/**
 * The start of a game that is a library. Write it once, as a function that adds components, messages and systems:
 *   VP_GAME(VizEngine::SceneRuntime& runtime) { runtime.AddSystem(...); }
 * There is none for the end, because the engine removes everything itself.
 */
#define VP_GAME(parameter) \
	extern "C" VP_GAME_EXPORT const char* VizPsycheGameBuild() { return VP_GAME_BUILD; } \
	extern "C" VP_GAME_EXPORT void VizPsycheGame(parameter)

namespace VizEngine
{
	/**
	 * The library of the game (Chapter 66d). The engine loads the one that the paths file names.
	 */
	class VizEngine_API GameLibrary
	{
	public:
		explicit GameLibrary(SceneRuntime& runtime) : m_Runtime(runtime) {}
		~GameLibrary() { Unload(); }

		GameLibrary(const GameLibrary&) = delete;
		GameLibrary& operator=(const GameLibrary&) = delete;

		/**
		 * Unload the old one, open this file, and call its VP_GAME(). Between two frames, and before a scene is loaded.
		 * @return False if the file is missing, is no game, was built in another way, or if its function has thrown.
		 * Then nothing of it is left, and the log says why
		 */
		bool Load(const std::filesystem::path& file);

		/**
		 * Remove everything that has been added since Load(), and then the library. The scene is empty afterwards.
		 * Pointers to components, and what else comes from the game, must not be used any more.
		 */
		void Unload();

		bool IsLoaded() const { return m_Library != nullptr; }

	private:
		SceneRuntime& m_Runtime;
		std::filesystem::path m_File;
		void* m_Library = nullptr;  // The name that the system has given it

		// How many there were before the game
		size_t m_Systems = 0;
		size_t m_Components = 0;
		size_t m_Messages = 0;
	};
}
