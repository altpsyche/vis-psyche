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
| 6 | Project file and CMake | `vizpsyche_add_game(MyGame MyGame.vizproject)` makes the library as `MODULE`, and writes the paths file with the place of the library. The file has the name of the game, so two games in one build do not write the same one. `Player` is built also for a project outside of the repository. For Visual Studio, `VS_DEBUGGER_COMMAND` starts the player. `vizpsyche_add_project()` stays for programs |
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

Not `SceneRuntime::Clear()`: it also removes systems of others, the path of the scene and the state of stop.

## Review
Tested by a fresh agent with the real engine library, EnTT, GCC and Clang, ASan and UBSan. I ran the five main cases again, with the same result.
1. **The first idea was not enough**, to remove each storage that is new. It works for components. But a group, a context variable, a function connected to an engine component, and a reactive storage stay behind, and the program crashes. A new registry solves all four, also in three reloads.
2. **The trap in it, found by me:** `swap()` of the entity storage also swaps its pointer to the registry, which then points to a temporary object. ASan: stack-use-after-return at the first `on_construct<entt::entity>`. Moving the registry to another one and back repairs all these pointers. Needs a test and a comment.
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
