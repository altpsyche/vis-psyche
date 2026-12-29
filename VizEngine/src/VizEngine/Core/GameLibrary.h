// VizEngine/src/VizEngine/Core/GameLibrary.h
// Chapter 66d: The Game as a Library — loads the code of a game, and unloads it without a trace.
// Chapter 66e: Reloading the Game — loads a copy, and replaces it when there is a new build. The text has a hash of all headers.
// Chapter 67f: Never Losing Work — says when the old game is about to go.
// Chapter 68: Installed Engine — asks for the kind of compiler, not for its version.
// Chapter 71f: Play Mode — LoadAgain, for a game without old values.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/FileWatch.h"
#include "VizEngine/Core/SceneRuntime.h"
#include <VizEngineHash.h>  // Written by the build (Chapter 66e)
#include <cstddef>
#include <filesystem>
#include <functional>
#include <utility>

// Engine and game only fit together if all of this is the same. The version of the compiler is not in it,
// because different ones fit (Chapter 68). The kind of compiler matters: EnTT makes the number of a type from its name,
// and GCC writes "A*" where Clang writes "A *"
#if defined(_MSC_VER)
	#ifdef __clang__
		#define VP_COMPILER_NAME "Clang for MSVC"
	#else
		#define VP_COMPILER_NAME "MSVC"
	#endif
	#ifdef _DEBUG  // Another standard library, with other sizes
		#define VP_COMPILER VP_COMPILER_NAME ", Debug"
	#else
		#define VP_COMPILER VP_COMPILER_NAME ", Release"
	#endif
#elif defined(_LIBCPP_VERSION)
	#define VP_COMPILER "Clang with libc++"
#elif defined(__clang__)
	#define VP_COMPILER "Clang"
#else
	#define VP_COMPILER "GCC"
#endif
#define VP_GAME_BUILD "engine " VP_ENGINE_VERSION " (" VP_ENGINE_HASH "), " VP_COMPILER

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
		/**
		 * @param letGo Runs in each Unload(). Forget there what else can come from the game (Chapter 66e)
		 */
		explicit GameLibrary(SceneRuntime& runtime, std::function<void()> letGo = {})
			: m_Runtime(runtime), m_LetGo(std::move(letGo)) {}
		~GameLibrary() { Unload(); }

		GameLibrary(const GameLibrary&) = delete;
		GameLibrary& operator=(const GameLibrary&) = delete;

		/**
		 * Unload the old one, open this file, and call its VP_GAME(). Between two frames, and before a scene is loaded.
		 * @param copies Folder for copies. The build can then write a new file while the game runs (Chapter 66e).
		 * Without it, the file itself is loaded, and ReloadChanged() does nothing
		 * @return False if the file is missing, is no game, was built in another way, or if its function has thrown.
		 * Then nothing of it is left, and the log says why
		 */
		bool Load(const std::filesystem::path& file, const std::filesystem::path& copies = {});

		/**
		 * If there is a new build that fits, replace the game. Call it between two frames, a few times per second.
		 * If VP_GAME() of the new one throws, the old one starts again (Chapter 66e).
		 * @param beforeUnload Runs while the scene and the old game are still there, and only if they will go (Chapter 67f)
		 * @return True if the game was unloaded. The scene is empty then, and GetScenePath() still knows the file
		 */
		bool ReloadChanged(const std::function<void()>& beforeUnload = {});

		/**
		 * Unload the game and load the same build again, so that its static variables are new (Chapter 71f). Between two frames.
		 * @param beforeUnload Runs in any case. Without a game, nothing else happens
		 */
		void LoadAgain(const std::function<void()>& beforeUnload);

		/**
		 * Remove everything that has been added since Load(), and then the library. The scene is empty afterwards.
		 * Pointers to components, and what else comes from the game, must not be used any more.
		 */
		void Unload();

		bool IsLoaded() const { return m_Library != nullptr; }

	private:
		std::filesystem::path MakeCopy() const;
		bool Start(const std::filesystem::path& file, void* library);
		void Close();  // Unload(), but the copy stays on the disk

		SceneRuntime& m_Runtime;
		std::function<void()> m_LetGo;
		std::filesystem::path m_Source;  // What the build writes
		std::filesystem::path m_Copies;  // The folder of this process. Empty: load m_Source itself
		FileWatch m_Watch;
		std::filesystem::path m_File;    // What is loaded
		void* m_Library = nullptr;  // The name that the system has given it

		// How many there were before the game
		size_t m_Systems = 0;
		size_t m_Components = 0;
		size_t m_Messages = 0;
	};
}
