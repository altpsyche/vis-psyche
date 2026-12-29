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
	#include <unistd.h>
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
	static std::string GetProcess() { return std::to_string(GetCurrentProcessId()); }
	static bool IsRunning(const std::string&) { return false; }  // Not needed: Windows does not delete a loaded library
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
	static std::string GetProcess() { return std::to_string(getpid()); }
	static bool IsRunning(const std::string& process)
	{
		std::error_code ignored;
		return fs::exists("/proc/" + process, ignored);
	}
#endif


	// ----- The same on all systems -----

	using GetBuildFunction = const char* (*)();
	using StartFunction = void (*)(SceneRuntime&);

	// Opens a library and looks whether it fits. Runs nothing of the game yet
	static void* OpenGame(const fs::path& file, const char* advice)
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
			VP_CORE_ERROR("The game does not fit this program. {}\n  Game:    {}\n  Program: {}", advice, build, VP_GAME_BUILD);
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

	// ----- Copies (Chapter 66e) -----

	// The build deletes it before it writes the library, and creates it again afterwards, see vizpsyche_add_game()
	static fs::path GetStamp(fs::path library) { return library += ".stamp"; }

	// What players have left behind that did not end normally
	static void RemoveOldCopies(const fs::path& folder)
	{
		std::error_code ignored;
		for (const auto& entry : fs::directory_iterator(folder, ignored))
		{
			if (!IsRunning(Paths::ToUtf8(entry.path().filename())))
				fs::remove_all(entry.path(), ignored);
		}
	}

	static void RemoveCopy(const fs::path& copy)
	{
		std::error_code ignored;
		fs::remove(copy, ignored);
		fs::remove(copy.parent_path(), ignored);  // Only works if it is empty
	}

	// Under a new name each time, or the system would give us the library that it has already.
	// Empty if there is no complete library
	fs::path GameLibrary::MakeCopy() const
	{
		std::error_code error, stampError;
		const auto time = fs::last_write_time(GetStamp(m_Source), stampError);

		static int s_Count = 0;
		fs::path copy = m_Copies / m_Source.stem();
		copy += "-" + std::to_string(++s_Count);
		copy += m_Source.extension();
		fs::create_directories(m_Copies, error);
		fs::copy_file(m_Source, copy, fs::copy_options::overwrite_existing, error);

		// If the next build has started in the meantime, a part of the copy can be missing. Opening it can end the program
		const bool isComplete = fs::last_write_time(GetStamp(m_Source), stampError) == time && !stampError;
		if (isComplete && !error) return copy;
		if (isComplete)
			VP_CORE_ERROR("Cannot copy the game to {}: {}", Paths::ToUtf8(copy), error.message());
		RemoveCopy(copy);
		return {};
	}

	// ----- Loading and unloading -----

	bool GameLibrary::Load(const fs::path& file, const fs::path& copies)
	{
		Unload();

		m_Source = fs::absolute(file);  // The system would look for a mere name in its own folders
		m_Copies = copies.empty() ? fs::path() : fs::absolute(copies) / GetProcess();
		m_Watch = {};
		fs::path next = m_Source;
		if (!m_Copies.empty())
		{
			RemoveOldCopies(copies);
			m_Watch.Add(GetStamp(m_Source));
			next = MakeCopy();
			if (next.empty())
			{
				VP_CORE_ERROR("There is no complete game {}. Build it again", Paths::ToUtf8(m_Source));
				return false;
			}
		}
		return Start(next, OpenGame(next, "Build it with the engine and the kind of compiler of this program"));
	}

	bool GameLibrary::ReloadChanged(const std::function<void()>& beforeUnload)
	{
		if (!m_Watch.HasChanged()) return false;

		// All that can fail without running the game comes before the old one goes
		const fs::path next = MakeCopy();
		if (next.empty()) return false;  // The build after this one will tell us
		void* library = OpenGame(next, "The engine has changed, so start the program again");
		if (!library)
		{
			VP_CORE_WARN("The old game goes on");
			RemoveCopy(next);
			return false;
		}
		VP_CORE_INFO("There is a new version of the game");
		if (beforeUnload) beforeUnload();  // Chapter 67f

		const fs::path old = m_Library ? m_File : fs::path();
		Close();
		if (Start(next, library))
		{
			RemoveCopy(old);
		}
		else if (!old.empty())
		{
			VP_CORE_WARN("The old version of the game starts again");
			Start(old, OpenGame(old, ""));
		}
		return true;
	}

	void GameLibrary::LoadAgain(const std::function<void()>& beforeUnload)
	{
		beforeUnload();
		if (!m_Library) return;
		const fs::path file = m_File;  // The copy. The build may be writing the other one
		Close();
		Start(file, OpenGame(file, ""));
	}

	// Calls VP_GAME() of an open library. After a failure, the library and its copy are gone
	bool GameLibrary::Start(const fs::path& file, void* library)
	{
		m_File = file;
		m_Library = library;
		if (!m_Library)
		{
			if (!m_Copies.empty()) RemoveCopy(m_File);
			return false;
		}

		m_Systems = m_Runtime.GetSystems().size();
		m_Components = ComponentRegistry::GetAll().size();
		m_Messages = Messages::GetAll().size();

		const auto start = reinterpret_cast<StartFunction>(FindFunction(m_Library, "VizPsycheGame"));
		const std::string error = CallGame([&] { start(m_Runtime); });
		if (!error.empty())
		{
			VP_CORE_ERROR("{}", error);
			m_Runtime.SwitchScene("");  // It can have asked for a scene before that (Chapter 66e)
			Unload();
			return false;
		}

		ComponentRegistry::ConnectHooks(m_Runtime.GetScene().GetRegistry());
		VP_CORE_INFO("Game loaded: {}", Paths::ToUtf8(m_Source));
		return true;
	}

	void GameLibrary::Unload()
	{
		if (!m_Library) return;
		Close();
		if (!m_Copies.empty()) RemoveCopy(m_File);
	}

	void GameLibrary::Close()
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

		// 4. Materials that the game has made, and what others keep of it (Chapter 66e)
		if (m_LetGo) m_LetGo();
		Assets::RemoveUnused();

		// 5. Nothing is left, so the library can go
		CloseLibrary(m_Library);
		m_Library = nullptr;
		if (IsInMemory(m_File))
			VP_CORE_WARN("The game is still in memory after unloading, with its old values. Does it have a thread_local variable? {}", Paths::ToUtf8(m_File));
	}
}
