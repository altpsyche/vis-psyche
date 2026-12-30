# Ch 73d: Pack Files

Status: grilling, continues after Ch 73c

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

## Idea, to be checked
The pack behaves like a folder: `Paths` gives names such as `<folder>/DuckPond.pack/assets/scenes/main.scene`, and one function reads them from the pack or from the disk.

## Open
The rest of the planning session.
