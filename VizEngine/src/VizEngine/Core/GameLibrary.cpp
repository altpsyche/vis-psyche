// VizEngine/src/VizEngine/Core/GameLibrary.cpp

#include "GameLibrary.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "Messages.h"
#include "Paths.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <exception>
#include <string>

#ifdef _WIN32
	#include <windows.h>
	#include <system_error>
#else
	#include <dlfcn.h>
#endif

namespace fs = std::filesystem;

namespace VizEngine
{
	// ----- What is different on each system -----

#ifdef _WIN32
	static void* OpenLibrary(const fs::path& file)
	{
		SetThreadErrorMode(SEM_FAILCRITICALERRORS, nullptr);  // No message box for a broken file
		return LoadLibraryW(file.c_str());
	}
	static std::string GetLibraryError()
	{
		const DWORD error = GetLastError();
		return "error " + std::to_string(error) + ", " + std::system_category().message(static_cast<int>(error));
	}
	static void* FindFunction(void* library, const char* name)
	{
		return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(library), name));
	}
	static void CloseLibrary(void* library) { FreeLibrary(static_cast<HMODULE>(library)); }
	static bool IsInMemory(const fs::path& file) { return GetModuleHandleW(file.c_str()) != nullptr; }
#else
	static void* OpenLibrary(const fs::path& file)
	{
		// NOW: if a function is missing, we hear it here, and not in the middle of the game.
		// LOCAL: nobody else uses its functions by accident
		return dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
	}
	static std::string GetLibraryError()
	{
		const char* error = dlerror();
		return error ? error : "unknown error";
	}
	static void* FindFunction(void* library, const char* name) { return dlsym(library, name); }
	static void CloseLibrary(void* library) { dlclose(library); }
	static bool IsInMemory(const fs::path& file)
	{
		void* library = dlopen(file.c_str(), RTLD_NOW | RTLD_NOLOAD);  // Only finds it, does not load it
		if (library) dlclose(library);
		return library != nullptr;
	}
#endif

	// ----- The same on all systems -----

	using GetBuildFunction = const char* (*)();
	using StartFunction = void (*)(SceneRuntime&);

	// Opens a library and looks whether it fits. Runs nothing of the game yet
	static void* OpenGame(const fs::path& file)
	{
		void* library = OpenLibrary(file);
		if (!library)
		{
			VP_CORE_ERROR("Cannot load the game {}: {}", Paths::ToUtf8(file), GetLibraryError());
			return nullptr;
		}

		const auto getBuild = reinterpret_cast<GetBuildFunction>(FindFunction(library, "VizPsycheGameBuild"));
		const std::string build = getBuild ? getBuild() : "";
		if (build == VP_GAME_BUILD && FindFunction(library, "VizPsycheGame")) return library;

		if (!getBuild)
			VP_CORE_ERROR("{} is not a game. It has no VP_GAME()", Paths::ToUtf8(file));
		else
			VP_CORE_ERROR("The game does not fit this program. Build both together again\n  Game:    {}\n  Program: {}", build, VP_GAME_BUILD);
		CloseLibrary(library);
		return nullptr;
	}

	// Returns the text of an exception. The exception itself can belong to the library, so it has to be gone before
	template <typename Function>
	static std::string CallGame(const Function& function)
	{
		try
		{
			function();
			return "";
		}
		catch (const std::exception& e) { return std::string("Exception in the game: ") + e.what(); }
		catch (...) { return "Unknown exception in the game"; }
	}

	bool GameLibrary::Load(const fs::path& file)
	{
		Unload();

		m_File = fs::absolute(file);  // The system would look for a mere name in its own folders
		m_Library = OpenGame(m_File);
		if (!m_Library) return false;

		m_Systems = m_Runtime.GetSystems().size();
		m_Components = ComponentRegistry::GetAll().size();
		m_Messages = Messages::GetAll().size();

		const auto start = reinterpret_cast<StartFunction>(FindFunction(m_Library, "VizPsycheGame"));
		const std::string error = CallGame([&] { start(m_Runtime); });
		if (!error.empty())
		{
			VP_CORE_ERROR("{}", error);
			Unload();
			return false;
		}

		ComponentRegistry::ConnectHooks(m_Runtime.GetScene().GetRegistry());
		VP_CORE_INFO("Game loaded: {}", Paths::ToUtf8(m_File));
		return true;
	}

	void GameLibrary::Unload()
	{
		if (!m_Library) return;
		Scene& scene = m_Runtime.GetScene();

		// 1. The entities. The behaviours end, and with them all that waits. Their last functions can still use the rest
		const auto clear = [&] { scene.Clear(); };
		if (const std::string error = CallGame(clear); !error.empty())
		{
			VP_CORE_ERROR("{}", error);
			CallGame(clear);  // All behaviours have ended now, but the entities are still there
		}

		// 2. What the engine calls
		std::vector<System>& systems = m_Runtime.GetSystems();
		systems.resize(std::min(systems.size(), m_Systems));
		ComponentRegistry::KeepFirst(m_Components);
		Messages::KeepFirst(m_Messages);

		// 3. What the registry still has from the game. The functions of the other types have to be connected again
		scene.Renew();
		ComponentRegistry::ConnectHooks(scene.GetRegistry());

		// 4. Materials that the game has made
		Assets::RemoveUnused();

		// 5. Nothing is left, so the library can go
		CloseLibrary(m_Library);
		m_Library = nullptr;
		if (IsInMemory(m_File))
			VP_CORE_WARN("The game is still in memory after unloading, with its old values. Does it have a thread_local variable? {}", Paths::ToUtf8(m_File));
	}
}
