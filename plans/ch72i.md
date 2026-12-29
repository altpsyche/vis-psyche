# Ch 72i: Creating and Opening Projects

Status: done (the user asked to take the recommended option for each decision, and to build it without a dialog)

Belongs together with [ch72j](ch72j.md). Both are built, written and delivered at once.

## Goal
The editor starts with a list of projects. The reader opens one with a click, adds one that is already on the disk, or makes a new one from a template. The editor finds the engine itself, so a project file is enough and nobody types a paths file any more.

The idea to keep: **one program shows one project. For another one, it starts again.**

## Facts from the code
- `Paths::Init()` reads a paths file that CMake wrote, once, before the log.
- `assets/input.json`, the layout of ImGui, the recovery (`SceneFiles`), the visibility and the browser places are all read once, when the program starts.
- `EditorApp` keeps about 20 members that belong to the open project.
- A component that nobody has registered keeps its values in the scene (`UnknownComponents`, Ch 58). So a scene can be opened without the code of its game.
- `FileDialog` can choose files and folders, but not the folder that is open, and not only folders.
- `Editor.paths.json` next to the program names the resources and the Sandbox (Ch 67b). The installed editor has no such file.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Split | Two chapters: 72i the start screen and the templates, 72j building the code | Recommended. Each has one idea, and 72i is already long |
| 2 | Another project in the same process? | No. The editor starts itself again with the project file, as Unity Hub, Unreal and Godot start their editor for one project | Recommended. All that is read once stays correct |
| 3 | Start screen | Another `Application` in the same program, with the same theme | Recommended |
| 4 | What an argument can be | A project file, a folder with one, or a paths file as before | Recommended |
| 5 | Where the engine is | `Editor.paths.json` next to the program, otherwise `../share/vizpsyche/resources` | Roadmap |
| 6 | The list | Name, folder, time, picture, star, search, order, missing ones in the color for warnings. Remove only takes a project off the list | Recommended, as in Godot and Unity Hub |
| 7 | Search a folder for projects | Yes, in a thread | Recommended, as in Godot |
| 8 | Templates | Folders with files, those of the engine and those of the user. `@NAME@` and `@CODE@` are replaced | Recommended. A new template needs no C++ |
| 9 | Which ones | "Empty" and "First Game" (a ball that collects gems) | Recommended |
| 10 | Pictures of projects | The last saved scene, or the first one that was open | Recommended, as in Unreal |
| 11 | At the start | The list, or the last project if the user wants that | Recommended |
| 12 | Back to the list | File, Projects... with Ctrl+Shift+Q, after the question about unsaved changes | Recommended, the key of Godot |

## Review
- **The start screen and the editor share the file with the window size.** Good: the window stays as it is. They must not share `imgui.ini`, or the list would write an empty layout over it. So the start screen has no such file.
- **Two editors at once** can change the list. It is read again before each change.
- **A name with characters such as ü** is a fine folder, but no name of a CMake target. The code name keeps letters and digits only, and gets `Game` in front if nothing or a digit is there.
- **A folder that is not empty** is refused, or the template would write over files of somebody.
- **If half of the files cannot be written**, the new folder goes again, but only if we made it.
- **`Paths` without a project**: `assets/` has no meaning. `Resolve()` must not turn it into a path of the working directory.
- **Starting a program**: on Linux, a child that nobody waits for stays as a zombie, and Ctrl+C in the terminal ends it too. So it gets a session of its own and another parent.
- **The game of a project** is not loaded in 72i. The editor opens it without its code and says so in the log. 72j changes that.

## Left out
A cloud list, online templates, templates made from an open project, versions of the engine per project (one package, one editor), renaming a project (Ch 73).

## Work
Engine: `Core/Paths`. Editor: `Core/ProjectList`, `Core/ProjectTemplates`, `Core/Programs`, `StartScreen` (new), `Panels/FileDialog`, `EditorApp`, `Core/Previews`, `Main.cpp`. Resources: `editor/templates`.

## Images
| Name | Shows |
|---|---|
| 72i-projects | The start screen with several projects |
| 72i-new | The window for a new project |
| 72i-first | The new project "First Game" in the editor |

## Open
Nothing.

## Results
- Trees of the book: every step builds without warnings, and ends like the engine. 533 test cases pass.
- Hidden window: list, search of a folder, star, order, missing project, remove, search, last project at the start, new project, and back with Ctrl+Shift+Q.
- The first version of the template "First Game" did not compile. The test of the installed engine builds both templates since then.
- Clang for Windows, in Wine: all tests pass. Not tried on a real Windows.
