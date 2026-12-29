# Ch 72j: Building the Code

Status: done (recommended options, see [ch72i](ch72i.md))

## Goal
The editor builds the C++ code of the open project in the background and loads it. Errors of the compiler are in the console, and a double click opens the file at the line.

The idea to keep: **the editor does not compile. It starts the tools, reads what they say, and never waits for them.**

## Facts from the code
- `vizpsyche_add_game()` writes a stamp file when the library is complete. `GameLibrary` watches it and replaces the game (Ch 66e).
- The library of a game is only known from its paths file, which CMake writes when it generates the build files (Ch 68).
- `Engine::Run()` ends if the game cannot be loaded. For an editor, that is wrong: a project whose code has a mistake could not be opened.
- `find_package(VizPsyche)` works only with an installed engine. The reader's editor is in a build folder.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Which compiler and tools | CMake, as on the command line. The project stays a normal CMake project | Recommended |
| 2 | Build folder | `build/editor` in the project. A build by hand in `build` does not disturb it | Recommended |
| 3 | When | When a project is opened, when a source file was saved, and with Ctrl+B. Both automatic ones are options | Recommended, as in Unity |
| 4 | Output | Read without waiting, in each frame. Mistakes with their color, the rest as notes | Roadmap |
| 5 | Going to a mistake | Double click in the console. The command for the code editor is an option, with `{file}` and `{line}` | Recommended |
| 6 | Editor in a build folder | The build folder gets the same package files as an installed engine (`export()`) | Recommended. Nothing to install before the first game |
| 7 | Compiler | The option, otherwise the kind that has built the editor | Recommended. Another kind would be refused (Ch 68) |
| 8 | Changed settings | The build folder is made again if the arguments for CMake are different | Recommended |
| 9 | Mistake in the code | The project is open, the last game that worked goes on | Recommended |
| 10 | Projects opened with a paths file | Not built by the editor. Who made the file also builds | Recommended |

## Review
- **A process has children** (CMake, Ninja, the compiler). To stop it, all of them have to end: a process group on Linux, a job on Windows.
- **A pipe that nobody reads** stops the compiler. So the output is also read while the window is in the background (10 times per second).
- **Error output and normal output** go into one pipe, or their order is lost.
- **A line can come in two halves.** Only complete lines are used, and the rest waits.
- **The language of the messages** follows the system. Our search for "error:" would fail in German, so the tools get `LC_ALL=C` (`VSLANG=1033` for Visual Studio).
- **Saving three files at once** should not start three builds. The search waits until nothing has changed for half a second, and a change during a build starts one more afterwards.
- **Two editors with the same project** would build in the same folder. Named as a limit.
- **Debugger on Windows** can lock the `.pdb` file. Not tried, stays in the roadmap.

## Left out
Making new C++ files from the editor, a debugger, building for the player (Ch 73b).

## Work
Engine: `Paths::SetGameLibrary`, `Engine::LoadGame`, `EngineConfig::NeedsGame`, build files for the package. Editor: `Process` in `Core/Programs`, `Core/BuildOutput`, `Core/GameBuild`, `CodeCommands` (new), `Core/LogHistory`, `Panels/ConsolePanel`, `EditorApp`, `Main.cpp`.

## Images
| Name | Shows |
|---|---|
| 72j-build | The progress in the menu bar while the game is built |
| 72j-error | A mistake in the console, and the number of mistakes in the menu bar |

## Open
Nothing.

## Results
- Trees of the book: every step builds without warnings, and ends like the engine. 551 test cases pass.
- First Game on a Ryzen 9 7950X3D with GCC: CMake 0.2 s, first build 8.1 s, no change 0.04 s, one file 8.1 s.
- Hidden window: First Game and a copy of DuckDuckRun are built and loaded with the scene kept, a mistake with its place, the command of the code editor with file and line, a new build after the correction. Also with the installed editor.
- "Ninja Multi-Config" links the engine that the editor runs with. Not tried with Visual Studio.
- The state of the build is behind the play bar, because at the right end it hid the name of the scene.
