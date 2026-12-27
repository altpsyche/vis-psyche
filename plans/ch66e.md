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
| 2 | How does the player notice it? | `vizpsyche_add_game()` writes a small stamp file after each successful link (`POST_BUILD`). `FileWatch` looks at this file, not at the library. Before each link, the build deletes it (`PRE_LINK`, added while building, see Results) |
| 3 | Copy | The library is copied to a new name in the user folder and loaded from there. Windows locks a loaded file, and Linux can crash if a loaded file is overwritten. The process ID is in the name, because two players can run. Old copies are deleted, errors there are ignored. Without a user folder, the library is loaded directly, and there is no reload |
| 4 | Order | Load the copy of the new one and check its text. Only if it fits, unload the old one. So a build that does not fit changes nothing |
| 5 | An exception from the new game's function | The old library is gone then. Its copy still exists, so the engine loads that one again. If that fails too, the scene stays empty until the next build |
| 6 | Where in the frame? | In `Engine::Run()`, with the other checks of Ch 57, after `PollEvents()`. It loads the scene at once. If the next frame loaded it, one black frame would be drawn |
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

## Results
Engine done on 2026-12-27. Chapter, pictures, `shots/ch66e.py` and roadmap are open.

- 244 tests pass, 6 of them new, in GCC Debug, GCC Release, and GCC and Clang with AddressSanitizer and UBSan. The only leak report has the known 183 bytes.
- Bit-identical to 592eb3e at frame 30: the test scene in Forward, Forward+ and Deferred, and the street in Forward.
- No new warnings.
- Real builds of MyGame while the player runs: changed number, compile error, missing function (`dlopen()` refuses it), exception in `VP_GAME()`, three builds in a row, 15 links as fast as possible, changed engine header, changed engine `.cpp`, two players, a killed player, `HotReload` off, no user folder. All as decided.
- A player with AddressSanitizer and UBSan (GCC), three reloads and one exception each: own sky, own texture, own shader for the renderer (each with a deleter in the library), `thread_local`, exceptions in `OnDisable()` and `OnDestroy()`. No errors.
- 50 reloads of a game with an own sky: Debug 187 MB at the start, 198 MB after the second one, 198 MB after 50. With AddressSanitizer 689 to 716 MB, not flat, but its quarantine and tables are in this number. GPU memory 122 MB, then 124 MB.
- I removed 20 single steps in `GameLibrary.cpp`, one after the other. The tests notice 19 (for three of them, I had to add a check). The last one (look for the stamp before copying) did nothing that the check after copying does not do, so it is gone.
- `Engine.cpp` needs a window, so no unit test sees it. Tried with the player: without the new renderer, an own sky and an own shader crash. If the scene is loaded in the next frame, there is one black frame (mean brightness 0). As built, none.
- The build works with Ninja and with Makefiles. "Ninja Multi-Config" only configured, with a dry run.

Cost, measured on an RTX 5080, MyGame in Debug:

| What | Time |
|---|---|
| End of the build to the new picture | 380 ms (289 to 478, 12 reloads). Almost all of it is waiting: four checks per second, and `FileWatch` wants two that agree |
| The picture stands still | 20 ms |
| The same without the shader cache of the driver | 350 ms |
| Street scene in the player, Debug | 506 ms. The textures are loaded again |
| Build after a change in `MyGame.cpp` | about 5 s |

Plan parts that were wrong or not complete:
- **The stamp after the link was not enough.** If a second build starts directly after the first one, the stamp of the first one is there while the linker writes again, and the player would copy half a library. So the build also deletes the stamp before the link, and the player looks at it again *after* copying. If it is still the same, the copy is complete. A unit test builds again and again while the player copies.
- **An exception can leave something in the renderer.** `VP_GAME()` can give a shader to the renderer and throw afterwards. In Ch 66d, this was open at the start of the program (seen in the code, not tried). Now each unloading goes through the same step.
- "Old copies are deleted" would have deleted the copies of a second player too. On Linux that works for a loaded file, but the second player could not go back to its old version. So only the copies of processes that do not run any more are deleted.
- The old message "Build both together again" is wrong in a reload, because they were built together. There it says "The engine has changed, so start the program again".

Decided while building:
- **The renderer: a new one at the same address.** The engine creates a new `SceneRenderer`, exchanges the contents with the old one (`std::swap`, so the class can be moved now), and destroys the old contents while the library is still there. It is a part of the 20 ms above, because the driver knows the shaders. Without its cache, it costs about 330 ms more. Nobody has to follow a rule, and a new setter of a later chapter cannot be forgotten. A pointer to the renderer stays right, one to its parts (`GetPostProcess()`) does not. What an application has set in the renderer is back at the defaults. The graphics settings of the user are applied again. `OnSceneLoaded()` comes afterwards and can set the rest.
- `GameLibrary` knows nothing about renderers. Its constructor takes a function that runs in each unloading (`letGo`). So the tests can check it without a window.
- While the new renderer is made, the log shows only warnings and errors. More than 50 lines on textures and framebuffers would hide the two that matter.
- **Which scene?** The one that was open, also if `VP_GAME()` asks for one. That request says where a new game starts. With it, each build would throw you back into the menu. If no scene was open, the request counts. If `VP_GAME()` throws, its request is forgotten.
- **The hash** is made by a small CMake script, `VizEngine/cmake/HashHeaders.cmake`, in a step of the build. It writes `VizEngineHash.h`, which `GameLibrary.h` includes, and only if the number is different. Without a change, the build has nothing to do. After a change of a header that the game does not use, the build compiles what includes this header, and in addition `Engine.cpp`, `GameLibrary.cpp`, `Player.cpp` and the game. Not done when CMake configures: that would also run `git submodule update` after each change of a header.
- The text is now `engine 1.0.0 (4c21e406), GCC 16.2.1 20261122, Debug`.
- Folder of the copies: `<user folder>/Player.game/<process>/libMyGame-1.so`, with a new number for each copy. `Load()` gets the folder as a parameter. Without it, everything is as in Ch 66d.
- With `HotReload` on, a game without a stamp does not start: "There is no complete game". So a player that you start during a build does not open half a file.
- A second version of the test game, `TestGame2`, is the same file with `TEST_GAME_VERSION=2`.

What the text must say:
- **A value in the scene file counts more than the one in the code.** The duck has `"Spin": { "Speed": 0.5 }`, so another number at `float Speed` changes nothing. `"Hop": {}` has no values, so `float Height = 1.0f;` is a good first example. The number inside of the system works too.
- Only an exception in `VP_GAME()` brings the old game back. One in `OnStart()`, in a system or in a coroutine still ends the program, as in Ch 66. A crash too.
- Pause, stop and the speed of the clock stay. If the old game has changed them, the new one starts with that.
- A new `.cpp` file of the engine is built, but the program still runs with the old one, and there is no message. The game is loaded again and works, because the headers are the same.
- Ch 66d must not be repeated: `Unload()` is now `Close()` plus deleting the copy.
- `libMyGame.so.stamp` is next to the library. Who copies a game to another place needs both, or `HotReload = false`. Note for Ch 73b.

Log of a reload, for `66e-log`:

```
[info] There is a new version of the game
[info] Game loaded: .../libMyGame.so
[info] Loading model: assets/Duck.glb
[info] Loaded 5 entities from .../duck.scene
```

After a changed header:

```
[error] The game does not fit this program. The engine has changed, so start the program again
  Game:    engine 1.0.0 (037803ec), GCC 16.2.1 20261122, Debug
  Program: engine 1.0.0 (4c21e406), GCC 16.2.1 20261122, Debug
[warning] The old game goes on
```

After an exception:

```
[info] There is a new version of the game
[error] Exception in the game: no luck today
[warning] The old version of the game starts again
[info] Game loaded: .../libMyGame.so
```

Limits:
- The hash does not see other compiler options, nor a new version of EnTT, glm or spdlog.
- A header that is not in the list in `CMakeLists.txt` is in the hash, but does not start a new calculation.
- If the scene file is broken at the moment of a reload, the scene is empty until the next build.
- Models and textures are loaded again each time.
- With a `thread_local` variable, each old version stays in memory. The reload works.
- If the user folder does not allow running programs (`noexec`), the game does not load. `HotReload = false` helps. Not tried.

What `capture.py` and the shots need:
- `66e-before` and `66e-after`: the shot has to change `MyGame/src/MyGame.cpp`, start `cmake --build` for the target `MyGame` while the player runs, and wait for the second line "Loaded 5 entities". At 1.5 s after this line, the duck is at the top of its jump. `Height` 1.5 is too high for the picture, so take 1.0.
- `Shot.edit` of Ch 57 only changes a file while the program runs. Here a build has to follow, so it needs a small addition, or `terminal.py`.
- `capture.py` must take a real time step (`seconds`), because the engine looks for new files by the real clock.
- `66e-log`: `terminal.py`, player in one terminal, build in the other.

Not tested: Windows and MSVC. `GetCurrentProcessId()`, the stamp in Visual Studio (`PRE_LINK`, `POST_BUILD`) and deleting a loaded DLL are written from memory of the documentation. There, the engine DLL is locked while the player runs, so after a change of the engine the linker should report an error and the game should not be built. A debugger can lock the PDB. Clang with the player was not tried, only its tests.
