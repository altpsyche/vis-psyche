# Ch 67b: The Editor Program

Status: done (text, images, tools and roadmap written 2026-12-28)

## Goal
The reader starts a program of their own, `Editor`. It opens a project, also a game that is a library, and shows its scene in a panel. Panels can be docked and rearranged, a camera of the editor flies through the scene, and the log is visible in a console. Options, themes and layouts follow in Ch 67c.

The one idea to keep: **the editor is an application like any other. It uses the engine from outside, and an exported game contains nothing of it.**

## Decisions
Decisions marked "derived" follow from the others or from the code and were not asked one by one.

| # | Question | Decision | Why |
|---|----------|----------|-----|
| 1 | What does it open? | Any project, with a paths file as argument (Ch 66d). Without one, the Sandbox project | A real game with its own components from the first editor chapter on. The start screen comes in 68b |
| 2 | Keys of the editor | ImGui, in code. Not the actions of Ch 64 | ImGui knows focus and combinations. The actions stay free for the game (68c) |
| 3 | Camera | Right button with WASD and QE flies, the wheel sets the flying speed meanwhile and moves forward otherwise, the middle button shifts. Orbit in 71 | A pivot needs a selection |
| 4 | Look | Own style, Roboto Medium, theme files. All of it in 67c | The user wants many options. 67b shows the plain look, 67c changes it |
| 5 | Division | 67b The Editor Program, 67c Preferences, 67d Themes and Layouts, 67e Scene Documents (divided again in the grill of 67c) | One chapter would be over 4000 lines and have two ideas |
| 6 | ImGui version | Tag `v1.92.8-docking` (derived) | The same version as today, so the Sandbox stays the same. 1.93 would change two things at once |
| 7 | Exporting ImGui | `IMGUI_USER_CONFIG` names a header of ours that sets `IMGUI_API` to `VizEngine_API`. A CMake target `VizEngineImGui` gives a program the include folder and this setting, and only the editor uses it (derived) | One copy with one context. Games and the Sandbox still cannot include `imgui.h` |
| 8 | Docking switched on | By the editor in `OnCreate()`, not in `UIManager` (derived) | The Sandbox and all games keep their panels as they are |
| 9 | Main function | The editor has its own, without `EntryPoint.h` (derived) | It needs another user folder, and a log history from the first line on. In 68b it also starts without a project |
| 10 | User folder | `Paths::SetUserFolder("Editor")` before `Log::Init()` (derived) | Log, layout and settings of the editor belong to no project. Only the engine and `EntryPoint.h` call `GetUserFile()`, no game does |
| 11 | Log in a panel | `Log::Init()` takes additional sinks. `LogHistory` of the editor is one, and keeps 1000 lines, warnings longest (derived) | Nothing changes for other programs, and the messages from before the window are there too. The `ringbuffer_sink` of spdlog cannot be cleared, gives messages no number, and copies all of them for each reader |
| 12 | Picture in the window | `EngineConfig::SceneInWindow`, true by default, false for the editor (derived) | The viewport is a view from `AddView()`. The camera of the scene is not used |
| 13 | Size of the viewport | Follows the panel in each frame, in pixels of the screen. A picture is stretched for one frame (derived) | Measured, see below. A panel that is hidden behind another one gets no picture and costs nothing |
| 14 | State of the game | `SetRunning(false)`, no play button (derived) | Behaviours do not start and systems do not run. Play mode is 68c |
| 15 | Default layout | `DockBuilder` from `imgui_internal.h`, only if there is no layout yet, and with Window > Reset Layout (derived) | The usual way, although ImGui calls it unfinished |
| 16 | Library without UI | `EditorCore`, a static library with `EditorCamera` and `LogHistory`. Panels are in the program (derived) | Both can be tested without a window. Later chapters add documents, undo and projects |
| 17 | Where it is built | Next to the player, also in projects of other folders (derived) | `build/bin/Editor build/bin/MyGame.paths.json` uses the same engine library as the game |
| 18 | Lights and cameras | View menu: shapes from Ch 61 for all of them, on at the start (derived) | They are invisible otherwise. The code exists |
| 19 | Console | Level filter, search, clear, copy, scrolls with the end unless one scrolls up (derived) | The rest is in 67c |
| 20 | Captured cursor | `UIManager` sets `ImGuiConfigFlags_NoMouse` while `Input::IsCursorCaptured()` (derived) | Otherwise the wheel scrolls the console while one flies. It was planned for Ch 77 |
| 21 | Commands | One table: name, default keys, function. The menu and the keys both read it (derived) | Used here for Quit, Reset Layout and the View menu. Keys that can be changed need only this table |
| 22 | Where the editor works in a frame | The camera moves in `OnUpdate()`, with real time and not game time. Shapes come from a `LateUpdate` system called `Editor: Shapes`. The panel only notes its size and whether one flies (derived) | No additional frame of delay, shapes need the world transforms, and a game can have a system called `Shapes` |
| 23 | Picture in the panel | `UIManager::Image()` (derived) | The only place that knows the texture of OpenGL, which Ch 107 has to change |
| 24 | Checks of ImGui | `ImGuiConfig.h` sends a failed `IM_ASSERT` to the log, also in a release build. The editor calls `IMGUI_CHECKVERSION()` (derived) | A forgotten `End()` would destroy memory without a word |

## Tried in a prototype (2026-12-28)
A copy of the engine with the docking tag, exported ImGui and a small editor, in a release build on Linux:
- It compiles, links and runs. 854 functions of ImGui are exported, and docking, the menu bar and `DockBuilder` work from outside of the library.
- The Sandbox project opens. `Spin`, `Hover`, `LookAt` and `MainLight` are unknown, which gives four warnings and no error.
- Without docking code of our own in the engine, `.imgui.ini` keeps the docked layout.
- A viewport of about 1900 x 770 that gets a new size in each frame needs 5.2 ms per frame, at most 7.0. Without a new size, it is 2.2 ms.

Not tried: Windows, where a missing export would show itself, and a scaled display.

## Results (2026-12-28)
Linux with an RTX 5080. Mouse and keys were simulated in a scratch copy, on a virtual display.

- Debug and release build without warnings of our own, and all tests pass.
- Flying, turning, shifting, wheel, speed, Ctrl+L, Ctrl+Q, menu, splitter, filter, search and Clear work. The wheel does not scroll the console during a flight. The console stays where one has scrolled to. Copy works too.
- A changed layout is there again after a restart, and Reset Layout works. A closed panel is open again after a restart, because only ImGui's layout is kept.
- All three render paths, sizes from 240 x 180 to 1700 x 1000, `sandbox.scene`, `street.scene`, a project without a scene (black picture), and a path that does not exist (message, end).
- Display scale 1.5 and 2 on Wayland: the picture has the size of the screen pixels (3200 x 1270 at 2). X11 with a scale was not tested.
- DuckDuckRun: compiles with the new engine and opens. After a new build while the editor runs, the camera stays.
- Sandbox before and after the change of the submodule: the same pixels in all three paths, except for the numbers of the time measurement.
- A frame without vsync: 0.89 ms with the viewport, 0.13 ms with a closed one.
- Windows: compiles with llvm-mingw and runs in Wine, also flying, docking and filter. All 251 tests pass. MinGW needs `-municode` for `wmain`. MSVC is not tested.
- `TestGame` of the tests cannot be opened in the editor. It needs an object that only the test program gives it.

Different from the plan:
- `LogHistory` keeps warnings and errors longer than other lines. A debug build writes about 3500 lines at its start, and with 1000 lines and "the oldest goes first", two of the four warnings of the Sandbox project were lost. Found while taking the picture of the console.
- `DrawEntityShapes()` has a new last parameter `activeCameraToo`. The camera of the scene is a normal object in the editor, but the Sandbox looks through it and must not see its lines.
- The camera uses `GetClock().GetUnscaledDelta()`, because the time of `OnUpdate()` is that of the game.

## Review
- **The camera must not jump after each build.** After a new build of the game, the engine loads the same scene again and calls `OnSceneLoaded()` (Ch 66e). The camera goes to that of the scene only if the path is another one.
- **The Sandbox idea of a layout per project was the default of the engine.** Without decision 10, each project would have a layout, a log and a window size of its own.
- **Two engines in one process.** An editor from one build folder that loads a game from another one would mix two engine libraries. Decision 17 avoids it, and the hash of Ch 66e refuses one that does not fit.
- **A game that cannot be loaded ends the program.** `Engine::Run()` does that today. The console is no help then, only the log file. Stays a limit until 68b.
- **Systems with `RunWhenStopped`** also run in the editor. Only the Sandbox has any, and it is no library. It stays a note for 68c.
- **A game that makes its level in code looks empty** in the editor. This is right, because the game does not run, and the chapter has to say it. DuckDuckRun is no example: its level is in a scene file and is visible.
- **No camera in the scene.** The editor starts at a fixed place that looks at the origin.
- **The captured cursor.** GLFW gives endless positions while the button is held, and ImGui believes them. Decision 20. A flight starts with a press on the picture and ends when the button is released, wherever the cursor is.

Found by the review of a fresh agent, and checked in the code where it matters:
- Decisions 20 to 24, and the reason for 11.
- `replay.py` does not compare the folder `Editor`, and takes the checkout in Ch 16 for an error once the submodule has moved. Both tools need a change, see Work.
- A missing export of ImGui already fails on Linux, because the engine hides all symbols. So the risk on Windows is smaller than the prototype suggested.
- Two editors at the same time share log, layout and settings. A sentence under Limits.
- Until 67c, the editor is small on a display with 200 % on Windows and X11. A sentence under Limits.
- All views show the lines of the editor. This matters with the game view, so it goes to the notes of 68c.

Hacks: `DockBuilder` is not a public part of ImGui. The picture is one frame behind the size of its panel.

## Left out
- Preferences: 67c. Themes, fonts, scaling, named layouts: 67d
- Everything that changes the scene, and saving: 67e and later
- Panels as windows of their own: later, because Wayland does not let a program place them
- Orbit, focus, picking, grid, statistics: 71
- Start without a project: 68b

## Work
Engine: ImGui submodule, `GUI/ImGuiConfig.h` (new), `VizEngine/CMakeLists.txt`, `Log`, `Paths`, `Engine` (`SceneInWindow`), `UIManager` (captured cursor).
Editor: `Editor/CMakeLists.txt`, `EditorCamera`, `LogHistory`, `Main.cpp`, `EditorApp`, `ViewportPanel`, `ConsolePanel` (all new).
Tests: camera, log history, user folder.
Tools of the book:
- `capture.py`: starts the editor, writes its layout (with docking data) into its user folder
- `replay.py`: compares `Editor` too. Only the last checkout of a submodule has to be the one of the engine
- `forward.py`: looks at `Editor/src` too

Steps, each one compiles and can be started:
1. ImGui with docking, exported. The Sandbox looks the same. Three commands for the submodule, the last one is `git add`, as in Ch 16
2. The program: its own `main()`, user folder, empty window with a menu bar and a dock space
3. The viewport, first with the camera of the scene
4. The camera of the editor. It must not jump after a new build of the game
5. The console
6. Default layout and Window menu
7. View menu with lights and cameras, then a game in the editor: MyGame from Ch 66d

## Images
| Name | Shows | How it is taken |
|------|-------|-----------------|
| Editor | Street, console, menu bar | `Editor` with `street.scene` |
| Before and after docking | Panels on top of each other, then docked | Step 3 and the end |
| Console | Warnings about unknown components, filtered | Sandbox project |
| Game | MyGame with its own scene | Editor with `MyGame.paths.json` |

## To try
- Wheel while flying, with the cursor over the console before the press
- Sandbox before and after the change of the submodule: same picture, pixel by pixel
- Panels at 200 % on Wayland and X11: the picture has the size of the screen pixels
- Resizing with SSR on: no reflections from the wrong size
- Windows: MinGW and Wine, before the text is written. MinGW has to be downloaded again (patch in `~/.cache/vis-psyche-scratch-2026-12-28`). MSVC stays untested until the checks on GitHub run

## Roadmap lines that change
- Rows 67b and 67c, new row 67d, total number of chapters. All mentions of "Ch 67c" for scene documents become 67d, also in 68c
- Notes of 67b about `UIManager` (docking is switched on by the editor) and about the user folder
- 68c: the editor needs no file for its actions, and a view needs a switch for the debug lines
- 77: `NoMouse` is done
- `CLAUDE.md`: chapter 67b in the list, and `Editor` in what is compared

## Open
Nothing.
