# Ch 73e: Versions and Tools

Status: done

## Goal
A project knows the version of the engine that it was made with, and the editor updates it if the user agrees. The start
screen says if CMake or a compiler is missing. An exported Windows game brings the runtime of Visual C++ along.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Split | Two chapters: 73e Versions and Tools, 73f Release 0.1. Checkpoint Begins becomes 73g | User |
| 2 | Additions to the editor | About window, engine version in projects, check for tools. (The user also chose the oldest Linux in the export, but Ch 73c shows it already) | User |
| 3 | Version | `0.1.0`, in this chapter and not in 73f | The versions in the projects depend on it |
| 4 | Templates | `find_package(VizPsyche REQUIRED)` without a number. The project file is the only place with the version | Now they say `1.0`, and the package refuses another minor version, so each update would break each project |
| 5 | Entry | `"engine": "0.1"` in the project file, without the last number | 0.1.1 only repairs things, so it needs no question |
| 6 | Older project | Question with the two versions: Update and Open, or Cancel. Updating writes the entry, and removes an old number behind `find_package(VizPsyche`. No entry counts as older | As in Unity, Unreal and Godot. The files of scenes have a version of their own (Ch 55) |
| 7 | Newer project | Warning: Open Anyway or Cancel. The entry stays | The editor cannot know what the newer version has added |
| 8 | Build without the editor | `vizpsyche_add_game()` reads the entry, and warns if it does not fit | Somebody may build in the terminal |
| 9 | Check for tools | On the start screen, in the background: CMake configures a tiny project with our package. The result is one line, with a hint for the system, and "Check Again" | It asks the same rules as a real build, so nothing is written twice |
| 10 | CMake on Windows | If it is not in `PATH`, the editor takes the one of Visual Studio, which `vswhere` finds | Visual Studio brings it, but does not put it into `PATH` |
| 11 | Runtime of Visual C++ | The build of a game writes down where its Visual Studio has the DLLs, and the export copies them next to the game. Not found: a warning with the link of Microsoft. Not for a Debug engine, whose DLLs nobody may pass on | They must be at least as new as the compiler of the game, so they cannot come from our package |
| 12 | About window | Version, system, graphics card, compiler, a button that copies this, all licenses, links to the book and to the list of problems. In a new menu Help | For reports of mistakes |

## Review
- **Decision 6 touches code of the user.** Only the number in one line of `CMakeLists.txt`, only after the question, and the old file goes into the trash of the system first.
- **The Sandbox and DuckDuckRun** have no entry. The Sandbox gets one. DuckDuckRun gets the question once.
- **The check needs seconds**, on Windows probably about five. So it runs once, and its result is kept until engine, `PATH` or preferences for the build change. It never stops anybody from opening a project.
- **Graphics card**: the name comes from `glGetString`, which stays inside `OpenGL/`. To look up: does the engine give it out already?

## Left out
- Download of a new engine, or a message about one: no network in the editor.
- Changes in scenes between versions: they have none yet.

## Work
Engine: `CMakeLists.txt` (version), `ProjectSettings`, `VizPsycheGame.cmake`, both templates.
Editor: new `Core/ProjectVersion`, `Core/ToolCheck`, `AboutWindow`; changed `StartScreen`, `EditorApp`, `GameBuild`, `GameExport`.
Steps: 1 version 0.1.0 and templates, 2 entry in the project file, 3 question when opening, 4 check for tools, 5 runtime in the export, 6 About window, 7 tests.
Roadmap: rows 73e to 73g and the total, notes, `CLAUDE.md`, "What's Next" of 73d. README: Visual Studio 2022 17.14 instead of 2019, and `pkg-config`.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 73e-tools | Start screen that misses a compiler | `PATH` without one |
| 73e-update | Question for an older project | Project without the entry |
| 73e-about | About window | Menu Help |

## To try
- `InstallRequiredSystemLibraries` of CMake: does it find the DLLs with `cl.exe` in Wine too?
- Time of the check for tools.

## Open
Nothing.

## Results
- 608 tests pass on Linux (Release), 605 on Windows with `cl.exe` 19.44 in Wine and the DLLs of Microsoft. No new warnings in Debug with GCC.
- **First complete export with Microsoft's compiler**: Windows CMake, `cl.exe`, folder and zip. The eight DLLs of the runtime are in it, 5.5 s. Without them, the program ends at once and says nothing (exit code 53 in Wine).
- **CMake of Visual Studio** was tried with a stand-in for `vswhere.exe`, because there is no real Visual Studio here.
- **Check for tools**: tried without a compiler and without CMake.
- `InstallRequiredSystemLibraries` fails if CMake for Linux builds for Windows, so it runs only on Windows. Without Visual Studio in the registry it needs `MSVC_REDIST_DIR`.
- `VP_ENGINE_VERSION` of the Sandbox project and new projects: "0.1". `ProjectSettings::Engine` stands at the end of the struct, because a test fills it by order.
- Change to the plan: the check runs at each start of the list and keeps no result. Simpler, and always true.
- For 73f: Roboto and Cousine (editor fonts) have no license text in the package.
- Debug: all 608 tests pass too. Each step of the chapter builds, and its tests pass.
- **DuckDuckRun of the reader** asks for `VizPsyche 1.0` since Ch 68, so it could not be built any more. Step 1 changes it.
- Not tried: a real Visual Studio, and the start screen on Windows in a window.
