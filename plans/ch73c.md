# Ch 73c: Export

Status: done

## Goal
The editor makes a folder out of the open project that somebody else can start, on a computer without the engine, CMake or a compiler. It contains the player under the name of the game, the engine library, the game library in a build for players, and only the assets that the game uses.

## Facts from the code
- `Paths` reads relative paths from the paths file (Ch 66d), and a program without an argument takes `<program>.paths.json` next to it. So a renamed player finds its game already.
- The installed player looks for the engine library in `$ORIGIN/../lib`, the one in the build folder has an absolute path. Neither works for a program next to its library.
- With `HotReload`, the game library is copied into the user folder and needs its stamp file (Ch 66e).
- `AssetFiles::Look()` follows an asset to all files behind it (Ch 72c). `UserSearch` also finds the names in C++ code (Ch 72d).
- `GameBuild` builds into `build/editor` with the type from the preferences (Ch 72j).
- The engine contains no code that writes a zip file. CMake can do it (`cmake -E tar --format=zip`), and the build needs CMake anyway.
- Sizes: player 0.4 MB, engine library 8 MB (7 MB without symbols). Of the resources, a game needs only `shaders`, not `editor`.
- Built on this computer, the engine library needs glibc 2.43, so it starts only on very new Linux systems.
- Stale notes in the roadmap: the large assets are not in the repository (35 files, 308 KB), and `VizEngine/src/resources` has no sky image any more.
- Tried with the project of the tests: a folder with the renamed player, both libraries, `engine/shaders`, the assets and a paths file with relative names. It was packed, unpacked and moved into `My Gäme`. The player found everything without an argument, once it was linked with `$ORIGIN`. The only thing that stopped it was the missing stamp file, because of `HotReload`.
- Size of the game library of that project: Release 0.6 MB, RelWithDebInfo 7.9 MB, Debug 9.7 MB. The last two contain paths of this computer. With `CMAKE_SKIP_RPATH=ON`, the Release library contains none. The engine library still has 13, also in Release.
- The zip of CMake keeps the right to execute a file.
- A Debug game fits into a Release engine, also with Visual Studio (Ch 72j). The installed engine has only one build.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Split | 73c Export, 73d Pack Files, 73e Release 0.1, 73f Checkpoint Begins | User. The pack comes after the export, because nothing makes a pack before there is one |
| 2 | A repository for the assets of the Sandbox | No. They stay, and the note in the roadmap goes | User. The large files were never in the repository |
| 3 | Assets that go along | Everything the game uses, from the first scene, the icon and the code. A list in the project file adds files and folders | User |
| 4 | Kinds of builds | Three: Release, Test, Debug | User. The offer was two |
| 5 | Extras | Zip file, Export and Run, icon in the Windows program, warning about the Linux version | User |
| 6 | What each kind contains | Release: optimized, no symbols, no console on Windows. Test: optimized, symbols, console. Debug: not optimized, assertions of the game, symbols, console, OpenGL mistakes in the log. All three have a log file and the same engine library | User |
| 7 | Asset files | Loose files in this chapter. Chapter 73d puts them into one pack file | User, see `ch73d.md` |
| 8 | Export from a terminal | Yes: `Editor --export Release MyGame.vizproject` | User |
| 9 | Where the settings are | The project file has an entry `export` with the name of the program and the list of extra files, so a team shares them. Kind, target folder and zip are kept for each user and project | Own choice. Godot also keeps presets in the project. Our `WriteProject()` leaves entries alone that it does not know, so the engine does not learn about the export |
| 10 | Target folder | `<project>/build/export/<kind>` at first, which git ignores | Own choice |
| 11 | A file is missing | The export goes on, and the window lists the name and who uses it. In the terminal it is a warning | Own choice. The name can be in a comment of the code |
| 12 | Unsaved changes | The window offers to save first. The export reads only files | Own choice |

## Review
1. **The player of a build folder** has an absolute path to the engine library. With `BUILD_WITH_INSTALL_RPATH` and `$ORIGIN;$ORIGIN/../lib` it finds the library in both places, because `bin` and `lib` are next to each other there too. The two entries were tried in a small project, installed. The one line for the build folder still has to be tried.
2. **`assets/input.json`** is read by the engine without anybody naming it, so a search from the first scene would lose the keys of the game. It always goes along.
3. **A search from the first scene is not `FindUnused()`**, which counts a file as used if any other file names it, even an unused one. The export follows `AssetFiles::GetUses()` from its roots: first scene, icon, `input.json`, names in the code, extra list.
4. **Names in code** can be in a comment. Then the game is a little larger. The window says why each file is there.
5. **Deleting the old export.** The target is only emptied if it contains a file that the export has written there itself. Any other folder that is not empty is refused, as are the project folder, the assets and folders above them. The new export is made next to the old one and replaces it at the end, so a failure keeps the old one.
6. **The build** is a `GameBuild` of its own in another folder, or the export would rebuild the game of the editor each time. It must not react to saved files.
7. **HotReload** goes off through an entry `export` in the paths file, with the kind. `EntryPoint.h` reads it, and for Debug it switches on the OpenGL messages. The default in `Engine.h` stays.
8. **No console on Windows** needs no second player: the subsystem is a number in the header of the program file, and `wmain` stays the start. The icon goes in with `UpdateResourceW`. Order: icon first, then the number. Both only in the copy.
9. **An engine that was built as Debug or RelWithDebInfo** gives a slow or very large game. The window warns. For Release on Linux, `strip` removes the symbols from the copies. If that program is missing, it is a warning.
10. **Licenses.** The package has no license texts of its libraries yet (Ch 68). They come into the resources as one file, and files named `LICENSE*` from folders with exported assets are added to it.

## Left out
- The pack file: Ch 73d. Runtime of Visual C++, older Linux systems, license questions of our own assets: Ch 73e.
- Export for another system: the game is C++, so it is built on the system where it runs.
- Icon of the window under Wayland: it needs a desktop file in the folders of the user, so an installer.
- Names that code puts together from parts: they need the extra list.
- The Sandbox cannot be exported, because its game is inside its program (Ch 66d). The window says so.

## Work
Engine: `Paths` (entry `export`), `EntryPoint.h`, `Player/CMakeLists.txt`, install path, `resources/licenses.txt`.
Editor, new in `Core`: `ExportFiles` (what goes along and why), `ProgramFile` (icon, console, needed Linux version), `GameExport` (steps, runs without a window). `GameBuild` gets a folder and a type. New `ExportWindow`, menu File. `Main.cpp`: `--export`.

Steps of the chapter:
1. A folder by hand: what a finished game needs. Paths file with `export`, player without absolute path
2. Which files go along, with tests
3. Build of its own for the export
4. Making the folder: copy, names, licenses, safe replacing
5. The program file: icon, console, needed Linux version
6. The window: kind, folder, list with sizes and reasons, extra files, progress, Export and Run, zip
7. From the terminal

Roadmap lines to change: rows 73c to 73f and the total, release row (0.1 after 73e, published when 73f was built with it), start of the game (73f), the ranges, the notes "Ch 73c" split between the four chapters, without the asset repository.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| `73c-window` | Export window with the list of files, sizes and reasons | Editor with the test project |
| `73c-missing` | A missing file and who names it | The same, after a texture was deleted |
| `73c-done` | Finished export with size, needed Linux version and buttons | The same |
| `73c-game` | The exported game in its own window | Started from another folder |

## To try
- Move the folder, start it without an argument, with a space and an umlaut in the path
- Export from the build folder and from the installed engine
- Windows program in Wine: icon, no console in Release
- Export again while the old one runs. A full disk or a read-only target

## Results
- Linux: 583 tests pass in Release and in Debug, the test of the installed engine passes, no warnings in the new files with `-Wall -Wextra`.
- Windows (`clang-cl`, Wine): builds, all tests pass. One export test failed first, because the program of the test is not a real one; it now looks for the warning about the missing file. A real `Player.exe` got the icon in seven sizes and lost its console, still starts and loads the game. No picture of it: the hidden display does not give one. Not tried: a real Windows, a complete export on Windows.
- The exported game runs from a folder with spaces and an umlaut, without an argument, and makes no `.game` copy.
- The installed editor exports (Debug kind). A second export works while a file of the first one is open.
- A folder with other files, and a target without the right to write, are refused with a clear message. Exceptions of `std::filesystem` are now written as "path: reason".
- Test project: 7.7 MB, zip file 3.4 MB.
- Added on the way: `Picker` puts the icon of a folder where the others have their picture.
- Book: replay has 0 failed instructions and no differences with the engine, forward.py finds nothing, each step from 2 to 7 builds without warnings.
- When committing: the link to `licenses.txt` in the chapter goes to `main`. First commit the engine, put its commit into the link, commit the book, then commit the new state of the submodule.

## Open
Nothing.
