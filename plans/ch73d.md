# Ch 73d: Pack Files

Status: done

## Goal
An exported game has all its assets and shaders in one file next to the program.

## Facts from the code
- For the pack: the engine opens files of a project or of its resources in about 12 places (`Image`, `Texture`, `Model`, `SceneFile`, `MaterialFile`, `Prefab`, `InputActions`, `Shader`, `Paths`), and asks in three more if a file exists. stb_image and tinygltf can both read from memory, and tinygltf takes functions of ours for the files next to a model (`SetFsCallbacks`).
- Compressing gains little: all files of the Sandbox and the shaders together have 207 MB, and 185 MB with zlib. PNG and JPG are compressed already.
- The library of the game cannot be in the pack, because the system only loads it from a file.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Asset files of an exported game | One pack file | User. Godot and Unreal do the same |
| 2 | Order | After the export (Ch 73c) | User |
| 3 | Format | Our own: a list of names and places, then the files as they are, without compression. The editor can list what is inside | User |
| 4 | Loose files | Stay possible with a checkbox. The pack is the default | User |
| 5 | Further packs | `Gems.1.pack`, `Gems.2.pack` next to the first one are read too. For each name, the highest number wins. `Editor --pack folder Gems.1.pack` makes one out of any folder | User. For updates, extra content and mods |
| 6 | Window for packs | List with names, sizes and search, and files can be taken out into a folder. No previews | User |

## Idea, checked against the code
The pack behaves like a folder. The paths file of an exported game says `"engine": "Gems.pack/engine"` and `"project": "Gems.pack/Gems.vizproject"`. `Paths` then gives names such as `<folder>/Gems.pack/assets/scenes/main.scene` without knowing about packs, and one new class `Files` reads a path from a pack or from the disk. Asset IDs, `Assets` and the game stay as they are. Godot (`FileAccess`) and Unreal (`PakPlatformFile`) also have one place that decides this.

Places that open files and have to change: `SceneFile` 162, `MaterialFile` 117, `Prefab` 178 and 1615, `Assets` 398, `InputActions` 178, `Shader` 151 and 191, `Model` 228 to 242 and 385, `Image` 78 to 99, `Texture` 25, 170 and 190, `ComponentFile` 235, `Paths` 74 (also asks for the folder `shaders`). They stay on the disk: `Settings`, `FieldFile`, `GameLibrary`, `FileWatch` (off in an exported game).

## Own choices
- `Files` is a part of `Game.h`, with `Read()`, `Exists()` and `List()`. Code that opens `Paths::Resolve("assets/story.txt")` with a stream would work in the editor and fail in the finished game, so the chapter says to use `Files`.
- The project file goes into the pack, the paths file stays next to the program. It says where the pack is.
- 64 bit places and sizes. A version number in the header, so that a later format is refused with a message.
- Each file has a check number. A damaged download gives a message with the name of the file, and no crash.
- No encryption: the key would be in the program, which everybody has. Godot offers it and says the same.
- Not inside the program file, as Godot offers: the two libraries are next to the program anyway.
- In the terminal: `--loose` for the other kind.

## Review
1. **glTF.** `LoadBinaryFromFile()` and `LoadASCIIFromFile()` read through the callbacks of `SetFsCallbacks()`, also the files next to a model. So these two calls stay, and only the callbacks are new. Seen in the header of our version, to be tried with a model in a pack.
2. **Order in the file.** The check numbers are known only after reading. So the writer leaves space for the list, writes the files, and fills in the list at the end. The size of the list is known before.
3. **Check number.** FNV-1a needs 0.16 s for 200 MB on this computer. All assets of the Sandbox have 198 MB. So each file can be checked whenever it is read.
4. **Untrusted packs.** With extra packs, a pack can come from anybody. Places and sizes are compared with the size of the file before anything is reserved. Taking files out refuses names with `..` or an absolute path, or a pack could write anywhere on the disk.
5. **Upper and lower case.** On Windows, `assets/Duck.png` also opens `duck.png`. In a pack it does not. The export compares each name with the names on the disk, and shows a wrong spelling as missing. This helps a Linux version too.
6. **Exporting while the game runs.** The running game has the old list in memory. The new pack has other places. The check number finds it, and the log says that the pack has changed. No crash.
7. **Threads.** The lists are read once at the start and never change. Each read opens the file for itself, so several threads can read (Ch 79).
8. **`Paths::OpenProject()`** asks for the folder `shaders` on the disk. It has to ask `Files`.
9. **Later chapters.** Loading in the background (Ch 79), audio (Ch 87, miniaudio can read from memory) and compiled shaders (Ch 99) all go through `Files`. A long piece of music would be in memory as a whole. A stream over a part of the pack can be added then.
10. **The extra packs contain no code.** Only assets, shaders and the project file can be replaced.

## Left out
- Compressing (the zip file does it for the way to the players), encryption, a pack inside of the program.
- An export that writes only what has changed.
- Previews of files in a pack.

## Work
Engine: new `Core/PackFile` (format: write, read the list, read one file) and `Core/Files` (`Read`, `Exists`, `List`, finds the packs). All places above use `Files`. `Game.h` includes it.
Editor: `GameExport` writes the pack, checkbox "One Pack File" (on at first), `--loose` and `--pack` in the terminal. New `PackWindow`: File > Open Pack..., and a button after an export.
Tests: the format, damaged packs, extra packs, names that lead out of the folder, every kind of asset loaded from a pack, an exported folder with a pack.

Steps of the chapter:
1. The format, with a writer and a reader
2. One place that opens files
3. Everything uses it: scenes, materials, prefabs, textures, shaders, models
4. The export writes a pack
5. Extra packs, and `--pack`
6. The window for packs
7. Tests

Roadmap lines to change: row 73d (extra packs, taking files out), and a note at Ch 79, 87 and 99 that files are read through `Files`.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| `73d-export` | Export window with the checkbox, after an export | Editor with a project from the template |
| `73d-folder` | The window for packs with the files of the game | The same |
| `73d-damaged` | One damaged file in the window for packs | A changed letter in the pack |
| `73d-game` | The game with another material from `Gems.1.pack` | The exported game |

## To try
- Start time with pack and with loose files, with the assets of the Sandbox
- A model with files next to it, a sky, a prefab, a shader with `#include`, all from a pack
- A pack that was cut off, one with a changed byte, one with a wrong version
- The Windows build in Wine

## Results
- 596 tests pass in Release, in Debug with `-Wall -Wextra`, and in the Windows build in Wine. The test of the installed engine passes.
- The assets of the Sandbox and the shaders (198 MB) are packed in 0.23 s from a disk in memory. The Sandbox starts and quits in 0.82 s from the pack and in 0.77 s from loose files, median of six, AMD Ryzen 9 7950X3D, files in memory. The difference is the check number and one more copy.
- The Sandbox from a pack shows the same picture as from loose files: HDR sky, prefabs, models with files next to them, shaders with `#include`.
- `DuckPond.1.pack` with one material makes the ball blue.
- Cut off, damaged list, wrong version: the game says so and does not start. One changed byte in a scene: the message names the scene and the pack, no crash.
- The tests have found one fault: `Files::List()` and `Files::Exists()` of the pack itself gave nothing, because the relative path is `.` there.
- Taking files out goes on after a damaged file, so that the others can be saved.
- Not tried: a window of an exported Windows game (no picture in Wine without a display, see Ch 73c).

## Open
Nothing.
