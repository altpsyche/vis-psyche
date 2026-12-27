# Ch 66d: The Game as a Library

Status: ready (the user approved it on 2026-12-27: smaller decisions are made without asking)

## Goal
A game without `main()`. It is a library that one player program loads, and unloads without a trace. The idea to keep: **what the library has given to the engine must be gone before the library is.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Which game code moves? | Only MyGame. The Sandbox stays one program | User. The street follows in Ch 73b |
| 2 | Chapters | The new library while the game runs is Ch [66e](ch66e.md) | User, after the review |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| 3 | What does a game export? | One function, through a macro in a new header `GameLibrary.h`. It gets the `SceneRuntime`, registers components and messages, and adds systems. There is no second function for the end: the engine knows what has been added since the start of the call |
| 4 | Class | `GameLibrary` in `Core/`, with loading and unloading. Without OpenGL, so that it can be tested. After unloading, it looks if the library is really gone, and warns if not (`thread_local` in a game keeps it loaded) |
| 5 | Player | Program `Player` in a folder of its own, a few lines. It gets the paths file as an argument, so one player starts any game. Without an argument: a short text that says how to use it. Title from the name of the project. `main()` in `EntryPoint.h` therefore needs `argc` and `argv`, and on Windows the text in UTF-16 |
| 6 | Project file and CMake | `vizpsyche_add_game(MyGame MyGame.vizproject src/MyGame.cpp)` makes the library as `MODULE`, and writes the paths file with the place of the library. The file has the name of the game, so two games in one build do not write the same one. `Player` is built also for a project outside of the repository. For Visual Studio, `VS_DEBUGGER_COMMAND` starts the player. `vizpsyche_add_project()` stays for programs |
| 7 | `EntryPoint.h` | No longer in `VizEngine.h`. Programs include it themselves: Sandbox and Player. The chapter explains the error that an old program gets (no `main`) |
| 8 | Loading | `RTLD_NOW` and `RTLD_LOCAL`, or `LoadLibraryW`. With `RTLD_LAZY`, a missing function would end the program only at the first call. The library itself, no copy. The copy comes in 66e |
| 10 | Does it fit? | The library also exports a text with compiler, compiler version, Debug or Release, and version of the engine. If it differs from that of the engine: error, not loaded. A change of an engine header is not seen, that comes in 66e |

| 9 | Where in the frame? | The engine loads before the first scene and unloads after `Application::OnDestroy()`, before `app.reset()`. Otherwise the types of the game are destroyed after `main()`, when the library is gone |
| 11 | An exception from the function of the game | Copy the text, leave the `catch` block, and only then unload, because the exception itself can belong to the library |

Order when unloading:
1. End all behaviours and clear the scene. Timers, coroutines and hidden values go with it
2. Remove systems, components and messages that came from the library, also the refused registration that `AddType()` keeps
3. **Give the scene a new registry**, and keep only its storage of entities, so that old handles stay invalid. `Scene::GetRegistry()` still returns the same object
4. `Assets::RemoveUnused()`, because a material can come from the game
5. Unload

Before all of it, the engine destroys its `SceneRenderer` (found while building, see Results).

Not `SceneRuntime::Clear()`: it also removes systems of others, the path of the scene and the state of stop.

## Review
Tested by a fresh agent with the real engine library, EnTT, GCC and Clang, ASan and UBSan. I ran the five main cases again, with the same result.
1. **The first idea was not enough**, to remove each storage that is new. It works for components. But a group, a context variable, a function connected to an engine component, and a reactive storage stay behind, and the program crashes. A new registry solves all four, also in three reloads.
2. **The trap in it, found by me:** `swap()` of the entity storage also swaps its pointer to the registry, which then points to a temporary object. ASan: stack-use-after-return at the first `on_construct<entt::entity>`. Moving the registry to another one and back repairs all these pointers. Needs a test and a comment. (Built simpler, see Results.)
3. So the constructor of `Scene` does not need to make all storages, as the roadmap said. That note goes away.
4. `ComponentRegistry::ConnectHooks()` has to run after each loading. The new registry has no hooks, and the constructor of `Scene` only connects its own.
5. With GCC, the library really goes only with `-fno-gnu-unique`. Without it, the next one goes on with the old values of its static variables. `vizpsyche_add_game()` sets it if the compiler knows it. The tests check that the library is gone, or they pass for the wrong reason.
6. `GetAll()` registers the engine's types at its first call. Call it before counting what is new.
7. `s_Types` is a deque because builders point into it. Removing moves elements, but no builder is alive then, and nobody in the engine keeps a `ComponentType*` between frames (checked).
8. `CPUTimer` keeps its names as `std::string`, `s_Ignored` and `s_Warned` only numbers (checked).
9. Rules for games, in the text: do not give own shaders or materials to `SceneRenderer`, they stay there. No `thread_local` with a destructor. The exported function needs `dllexport`, not `VizEngine_API`.
10. Library and player must share one engine library. MyGame compiles its own copy of the engine, so both come from the same build. Ch 68b changes that.
11. A game has no `OnImGuiRender()`, so it has no panels of its own. Limit.
12. `capture.py` starts only `build/bin/<project>`. It has to learn the player and its argument.

## Left out
A new library while the game runs (66e), keeping the state (67), loading a game in the editor (67, 68), installed engine (68b), export (73b), the game parts of the Sandbox (73b).

## Work
`Core/GameLibrary.h/.cpp`, `ComponentRegistry`, `Messages`, `SceneRuntime` (removing), `Scene` (new registry), `Engine.cpp`, `Paths` (library, argument), `EntryPoint.h`, `VizEngine.h`, both CMake files, `Player/`. A small library for the tests. MyGame: `CMakeLists.txt`, `src/MyGame.cpp` with one system and one behaviour, project file.

Steps of the chapter:
1. Why a game should have no `main()`
2. What a library is at run time, and one exported function
3. `EntryPoint.h` leaves `VizEngine.h`
4. Loading: open, check, call
5. The player and the paths file
6. MyGame as a library
7. Unloading, and the crash if something stays behind
8. Tests: load, use, unload, use the scene, ten times. Group, context variable, connected function. Refused registration. Wrong build text. Missing and empty file

Roadmap: row 66d, remove the notes that are done. Notes for 67 and 68: use `GameLibrary`, not a second way.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 66d-player | MyGame in the player | Real run |
| 66d-usage | Terminal: the player without an argument, and with a library that does not fit | `terminal.py` |

## To try
- Load and unload 50 times with AddressSanitizer
- Remove each step of the unloading once, and look if the test fails

## Open
Nothing.

## Results
Engine done on 2026-12-27. Chapter, pictures, `capture.py`, `shots/ch66d.py` and roadmap are open.

- 238 tests pass, 7 of them new, in GCC Debug, GCC Release, and GCC and Clang with AddressSanitizer and UBSan. The only leak report has 183 bytes, inside the NVIDIA driver, as before.
- The tests of the game library 5 times in a row, with GCC and Clang and both sanitizers. One of them loads ten times, so 50 times: no errors.
- 2000 times load, use, unload in one process: 64 KB more memory after 50, and nothing after that.
- Bit-identical to f06b9b3 at frame 30: the test scene in Forward, Forward+ and Deferred, and the street in Forward.
- I removed or changed 23 single steps, one after the other. A test notices each of them. The step in `Engine.cpp` (`m_SceneRenderer.reset()`) needs a window, so no test sees it: there, only the player crashed. For `-fno-gnu-unique`, the static variables keep their old values and the warning comes.
- MyGame in the player, with sanitizers: normal end, scene loaded twice, a system, `VP_GAME()`, `OnStart()`, `OnDisable()`, `OnDestroy()` and a coroutine that throw a class of the library, `thread_local`, an own sky, an own shader. No errors.
- The old MyGame of Ch 65b does not link any more: "undefined reference to `main`".
- No new warnings with `-Wall -Wextra -Wpedantic`.
- CMake also configures with several build types ("Ninja Multi-Config"): one paths file for each type.

Cost, test game: load 0.16 ms, unload 0.02 ms in Release, 1.1 and 0.09 ms in Debug. The library has 0.6 MB in Release and 9.8 MB in Debug.

Plan parts that were wrong or not complete:
- **The renderer belongs to the order.** It keeps the maps of the last sky, and every shader that the game gives to it. Without `m_SceneRenderer.reset()` before the unloading, a game with an own sky crashed at the end. So the rule of review point 9 (no own shaders for `SceneRenderer`) is not needed in this chapter. In 66e it comes back.
- **The list of the entities stays, and so do functions connected to it** (`on_construct<entt::entity>()`). `Scene::Renew()` disconnects them.
- **The trap of the swap needs no detour.** First exchange the two lists of entities, then the two registries. `swap()` of the registries sets all pointers again. In the other order, the test fails.
- A forgotten `std::make_shared<Texture>()` of the game seems to do no harm on Linux, probably because the linker takes the same function from the engine. With a deleter of its own, it crashes. So a game that works is no proof.

Decided while building:
- The macro is `VP_GAME(VizEngine::SceneRuntime& runtime) { ... }`. It exports `VizPsycheGameBuild()` and `VizPsycheGame()`.
- The text: `engine 1.0.0, GCC 16.2.1 20261122, Debug`. The version comes from `project()` in CMake, as `VP_ENGINE_VERSION`.
- The sources stand behind the project file in `vizpsyche_add_game()`, and the function calls `add_library()` itself. Nobody can write `SHARED` by mistake.
- The key in the paths file is `library`, empty for a program. The paths file is next to the player.
- The engine loads after `OnCreate()`, so that what the application adds comes before the game and stays. If the game does not load at the start, the program ends with exit code 1.
- Any program with `EntryPoint.h` takes a paths file as argument, also the Sandbox. The text without an argument is therefore in `EntryPoint.h`, and comes only if there is no paths file next to the program.
- On Windows, `EntryPoint.h` defines `wmain()`. The linker of Visual Studio finds it by itself. MinGW would need `-municode`.
- `ComponentRegistry::KeepFirst(count)` and `Messages::KeepFirst(count)` instead of a list of what is new.
- If a behaviour throws at its end, `Clear()` runs a second time. All have ended then, and the functions of `OnRemoved()` still run.
- `Load()` calls `ConnectHooks()` itself, and `Unload()` too, for the components of the application.
- The game of the tests is in `Tests/game/`. `WrongGame` says that it comes from another build. The reader can start it: `build/bin/Player build/bin/WrongGame.paths.json`. Good for "Check it" and for `66d-usage`.
- The game for the tests counts its loads in an `inline` variable. It is 1 each time only if the old library was really gone.

MyGame, from Ch 65b to here (66, 66b and 66c do not touch it):
- `CMakeLists.txt`: the three lines `add_executable`, `target_link_libraries`, `vizpsyche_add_project` become `vizpsyche_add_game(MyGame MyGame.vizproject src/MyGame.cpp)`.
- `duck.scene`: the duck gets `"Hop": {}` behind `"Spin"`.
- `MyGame.vizproject` stays.
- `src/MyGame.cpp`, tested. The class `MyGame`, `CreateApplication()`, title and size are gone:

```cpp
// MyGame/src/MyGame.cpp
// Chapter 65b: The engine draws. What is left is the game.
// Chapter 66d: The game is a library, and the player starts it.

#include <VizEngine.h>

// Turns an object around its vertical axis
struct Spin
{
	float Speed = 0.5f;  // Radians per second
};

// Jumps, waits, and jumps again
struct Hop : public VizEngine::Behaviour
{
	float Height = 0.5f;
	float Pause = 1.0f;  // Seconds between two jumps

	void OnStart() override { Run(HopForever()); }

	VizEngine::Task HopForever()
	{
		const float ground = Get<VizEngine::Transform>().Position.y;
		while (true)
		{
			co_await VizEngine::Seconds{ Pause };
			for (float time = 0.0f; time < 1.0f; time += static_cast<float>(VizEngine::GameClock::StepTime))
			{
				Get<VizEngine::Transform>().Position.y = ground + Height * 4.0f * time * (1.0f - time);
				co_await VizEngine::NextStep{};
			}
			Get<VizEngine::Transform>().Position.y = ground;
		}
	}
};

VP_GAME(VizEngine::SceneRuntime& runtime)
{
	VizEngine::ComponentRegistry::Register<Spin>("Spin")
		.Field("Speed", &Spin::Speed, { -3.0f, 3.0f });
	VizEngine::ComponentRegistry::Register<Hop>("Hop")
		.Field("Height", &Hop::Height, { 0.0f, 3.0f })
		.Field("Pause", &Hop::Pause, { 0.1f, 5.0f });

	runtime.AddSystem("Spin", VizEngine::Phase::Update, [](VizEngine::Scene& scene, float deltaTime)
		{
			for (auto [entity, transform, spin] : scene.GetRegistry().view<VizEngine::Transform, Spin>().each())
				transform.Rotation.y += spin.Speed * deltaTime;
		});
}
```

- Start: `build/bin/Player build/bin/MyGame.paths.json`. On Windows, `build\bin\Debug\Player.exe build\bin\Debug\MyGame.paths.json`. Visual Studio starts it with F5 if MyGame is the startup project.
- The old program `build/bin/MyGame` stays in the build folder. Delete it.

What the text must say:
- `SandboxApp.cpp` needs `#include <VizEngine/EntryPoint.h>`. Without it: no `main`. With it in a game: a library with a `main()` that nobody calls, and no `CreateApplication()`, so the error should be a missing function when loading (not tried).
- The files of the user are now named after the player: `My Game/Player.log`, `Player.settings.json`. The places of the windows from before are not used any more.
- The scene is empty after unloading, also of what the application has put into it.
- A pointer to a component, an own mesh or an own material that the application keeps outside of the scene must not survive the unloading.
- Rules for games: no `thread_local` with a destructor, end your threads, one `VP_GAME()` per library.
- A game cannot change title and size of the window at the start, and has no `OnImGuiRender()`, `OnEvent()` or `OnRender()`.
- The check does not see a changed engine header, and no other compiler options such as a sanitizer.
- Two games with the same project name share one folder of the user.

`capture.py` needs, in the text phase:
- `build_program()`: for `state.project`, if `build/bin/<project>` does not exist, return `build/bin/Player` and the argument `build/bin/<project>.paths.json`.
- `take()`: start `[program, argument]`, read the project name from this paths file and not from `<program>.paths.json`. The ImGui file is `Player.imgui.ini`.
- The size of the window is in `Player/src/Player.cpp` now. As in `shots/ch65b.py`, a `changes` entry of the state can set `config.Width = 960;` there.
- The capture code in `GLFWManager.cpp`, `Engine.cpp` and the Sandbox stays as it is (tried with a script of my own, not with changes in `capture.py`). `add_capture_code()` still finds `#include <VizEngine.h>`.
- `replay.py` needs nothing new: `../MyGame` is built after the engine, as before.

Not tested: Windows and MSVC. The Windows parts (`LoadLibraryW`, `GetProcAddress`, `wmain`, `dllexport`, `VS_DEBUGGER_COMMAND`) are written from memory of the documentation and never compiled.
