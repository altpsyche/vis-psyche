# Ch 66e: Reloading the Game

Status: ready (the user approved it on 2026-12-27: smaller decisions are made without asking)

## Goal
Change the code of the game, build it, and see the change in the window that is already open. The idea to keep: **reloading code is unloading and loading. The hard part is to know when, and whether the new one fits.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | What happens to the game? | The scene file is loaded again, the state is lost | User. Keeping the state belongs to the copy of the scene in Ch 67 |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| 2 | How does the player notice it? | `vizpsyche_add_game()` writes a small stamp file after each successful link (`POST_BUILD`). `FileWatch` looks at this file, not at the library |
| 3 | Copy | The library is copied to a new name in the user folder and loaded from there. Windows locks a loaded file, and Linux can crash if a loaded file is overwritten. The process ID is in the name, because two players can run. Old copies are deleted, errors there are ignored. Without a user folder, the library is loaded directly, and there is no reload |
| 4 | Order | Load the copy of the new one and check its text. Only if it fits, unload the old one. So a build that does not fit changes nothing |
| 5 | An exception from the new game's function | The old library is gone then. Its copy still exists, so the engine loads that one again. If that fails too, the scene stays empty until the next build |
| 6 | Where in the frame? | In `Engine::Run()`, directly before `SwitchScene()`. In `OnUpdate()` of the player, one black frame would be drawn |
| 7 | Does it still fit? | A hash of the engine's public headers, made at build time, joins the text of Ch 66d. The error says: the engine has changed, start the player again |
| 8 | Pause, stop, scene | Stay as they are. The scene that was open is loaded again, not the start scene |
| 9 | `EngineConfig::HotReload` | Switches this off too |

## Review
Tested by a fresh agent with GCC and Clang:
1. **Waiting until size and time stay the same does not work.** While linking a file of 477 MB, GNU ld stood still for 1.7 s at size 0, and for 0.5 s shortly before the end. The engine looks four times per second.
2. **A half library gives no error.** 47 of 199 cut files ended the program inside `dlopen()`. So the player must never open one, see decision 2.
3. **Version and compiler are the same after a change of an engine header.** One new member in `Scene`, and the game read wrong memory without a message. MyGame builds its own engine, so one `cmake --build` changes both while the player runs. So decision 7. If the hash is difficult with CMake, compare the time and size of the engine library at the start with those of now.
4. Not tested: the new library loaded while the old one is still there. No clash is expected with `RTLD_LOCAL` and `-fno-gnu-unique`. **Test this first**, decision 4 depends on it.
5. On Windows, a debugger can lock the PDB, so the next build fails to link. Named as a limit, not tested.

## Learned in Ch 66d
- **Review point 4 is tested**: the new library was opened while the old one still ran, then the old one was unloaded and the new one started. 50 times, GCC and Clang, with both sanitizers: no error, and new static variables each time. So decision 4 works. `OpenGame()` in `GameLibrary.cpp` opens and checks without running anything of the game, so in `Load()` only the order changes: `OpenGame()` first, then `Unload()`. But then the same file must not be loaded twice, or the old one never goes. The copy with a new name solves that.
- **The renderer has to be handled.** It lives on during a reload, and keeps the maps of the last sky and shaders from the game. At the end of the program, Ch 66d destroys it before the unloading. In a reload, either do the same (all shaders are compiled again, and an application that keeps a pointer to it, as the Sandbox does, has a wrong one), or let it forget the maps, and make it a rule that a game gives it no shaders. Test with a sky whose textures have a deleter of their own. With `std::make_shared`, the mistake did not show.
- `Unload()` calls `Assets::RemoveUnused()` on an empty scene, so all models and textures are loaded again. Measure it with a large scene.
- `VP_GAME_BUILD` in `GameLibrary.h` is the text that the hash joins.
- `Unload()` keeps pause, stop and `GetScenePath()`. The game can have asked for a scene in `VP_GAME()`, which counts more than the start scene. For a reload, decide who wins.
- Loading and unloading cost under 2 ms. The time of a reload is the building.
- `Tests/game/TestGame.cpp` can be built a second time with a definition for the second version.

## Left out
Keeping the state (67), building from the program itself (68).

## Work
`GameLibrary` (copy, watch, order), `Engine.cpp`, `VizEngine/CMakeLists.txt` (stamp, hash), `UIManager` or log for the message, tests with two versions of the small test library.

Steps of the chapter:
1. What we want to see: a number changes, the duck turns faster
2. Why the file itself is a bad signal, and the stamp
3. A copy
4. The new one first, then the old one goes
5. The engine has changed
6. A game that throws at the start
7. Tests, and "Check it" with real builds

Roadmap: row 66e, Part XIV and Phase 3 complete. Note for 67: keep the state, use the same way.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 66e-before / 66e-after | The same window before and after a build, with a visible change | `terminal.py`, as `ch57_log` |
| 66e-log | Terminal with the lines of the reload | `terminal.py` |

## To try
- Reload 50 times with AddressSanitizer, memory does not grow
- Time from the end of the build to the new picture

## Open
Nothing.
