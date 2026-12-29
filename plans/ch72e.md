# Ch 72e: Importing Files

Status: done

Belongs together with [ch72f](ch72f.md). Both are built, written and delivered at once.

## Goal
The reader drops files from the file manager on the editor. A window shows everything that belongs to them, what is missing, and what has the same name as a file of the project. Then the files are copied into the project, and a model that was dropped on the viewport stands in the scene.

The idea to keep: **a file seldom comes alone.** Importing means to find out what else it needs, and where each part gets its place.

## Facts from the code
- GLFW has a drop callback, and nothing in the engine uses it yet. On Windows and X11, GLFW sets the mouse position before the drop. On Wayland, the handler for motion during a drag is empty (`wl_window.c`, `dataDeviceHandleMotion`), so the position is an old one.
- `Paths::Clean()` accepts absolute paths. `Paths::Resolve()` does too, so `AssetFiles::Look()` and `ReplaceNamesInModel()` should work for a model outside of the project without a change. A test has to prove it.
- `stb_image` decodes TGA and BMP as it is built today (tested with two small files). Endings are listed in `AssetList.cpp:50` and `ComponentEditing.cpp:137`.
- Assets that change on the disk are loaded again while the editor runs (Ch 57).

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | After a drop | User: an import window with all files, missing ones marked, the target folder filled in and changeable. "Do not ask again" makes later drops go straight in, unless there is a conflict or something is missing | On Wayland the place of the drop is not known at first |
| 2 | Same name | User: Replace, Keep Both or Skip for each file, and one choice for all. Equal files are skipped by themselves. The replaced file goes into the trash first | Updating a texture is the most common import |
| 3 | Formats | User: TGA and BMP are added. FBX, OBJ and Blender files are refused with a message that names glTF | The image library reads both |
| 4 | Model of several files | User: a folder of its own with the name of the model, inner folders as they were, with a checkbox. A single `.glb` gets no folder | Textures of two models never collide |
| 5 | Drop on the viewport | User: import, then place models and prefabs there, as one step of the history. Not while the game plays | |
| 6 | Files of another project | User: everything behind a scene, prefab or material comes along, to the same paths | Unreal calls it Migrate |
| 7 | Size | User: two chapters, delivered at once. The file dialog and "Import Again" are Ch 72f | About 1,800 lines together (estimate) |

Decided without a question:
- One list of "from here, to there" is made first, then shown, then carried out, as in Ch 72d. The texts inside of the files are repaired with the same list (`NewNames`), so Keep Both also works for the texture of a model.
- "Equal" compares the text after this repair, not the bytes of the source.
- Copying runs in a thread, with progress and Cancel. Each file is first written next to its target under another name. Only when all are there, the main thread puts the old ones into the trash and gives the new ones their names. So a cancelled or failed import leaves nothing behind.
- A dropped folder keeps its structure. Known kinds are chosen, everything else is listed but not chosen.
- A file from inside this project is not imported. The browser shows it.
- Names that a project cannot have (Ch 72d, `CheckFileName`) are changed and marked in the list.
- An import is not a step for undo. Undo removes the placed object, not the files.

## Review
- **Wayland position.** After a drag ends, the compositor should tell the window again where the pointer is (`pointerHandleEnter`), and GLFW passes that on. If this works, waiting a few frames gives the right folder and the right place in the viewport. It has to be tried with a real drag. Without it, the open folder and the middle of the view are used.
- **Dropping a very large folder**, such as the home folder: the search runs in the thread and stops with a message after a limit.
- **A texture above the model** (`../textures/wood.png`): the folder of the model has to begin at the folder that contains all its files. Otherwise the way leaves the target.
- **A drop while a question is open** waits for the answer. While the game plays, it is refused with a message.
- **Replacing a file with unsaved changes.** The open scene: the editor asks (Ch 67f). A material: the unsaved values stay, with a warning (Ch 70c). A prefab: the unsaved values of its materials are lost (`Assets::ReloadChanged()`). So the window marks such a conflict before the import.
- **Which folder is the project of a foreign scene?** The nearest folder above with the name `assets`. If there is none, only the file is imported and the names are listed as missing.
- **`.glb` files that name files outside** are still not read. The limit stays, and the text says so.

## Left out
Converting FBX and OBJ, settings for each import such as scale, looking at the file before the import.

## Work
Engine: `FileDropEvent` (`Events/ApplicationEvent.h`), callback in `GLFWManager`.
Editor: `Core/FileImport` (new: the list, copying), `ImportWindow` (new), `AssetFiles`, `AssetList`, `ComponentEditing`, `AssetPanel` and `ViewportPanel` (what is below the mouse), `FileCommands`, `EditorApp`. `Tests/src/FileImportTests.cpp` (new).

Steps: 1 files fall on the window, 2 what belongs to them, 3 where they go and what is in the way, 4 copying in a thread, 5 the window, 6 TGA and BMP, 7 into the scene, 8 from another project.

## Images
| Name | Shows |
|---|---|
| 72e-window | A model with its textures, one missing |
| 72e-conflict | Files with the same name, each with its choice |
| 72e-folder | The browser with the new folder of the model |
| 72e-viewport | The model in the street at the place of the drop |
| 72e-project | A prefab of another project with everything behind it |

The drop event is sent by the capture code. The rest is the program of the reader.

## To try
- Real drags from a file manager on Wayland and X11. If the hidden display cannot do it, the user tries it once.
- Time to copy 1,000 files, and to search a folder with 10,000.

## Results
- Changed while building: `SceneFiles::TakeContents()` (new). Models and skies are not reloaded by the engine (Ch 57), so replaced textures of a model did not show in the open scene. Now `Follow()` of Ch 72d forgets those models and loads the scene again. History and selection stay.
- Placing waits until that load is over (`Phase::Placing`).
- What the user drops counts as dropped, also if every file is in the project already. Then no window comes, and the model is placed.
- No second folder "chair/chair" if the chosen folder has the name of the model already.
- The loop that looks for missing folders did not end if not even the root exists, such as a drive of Windows that is gone.
- Tests: 508 cases with Ch 72f, Release and Debug on Linux, clang-cl build in Wine. No warnings with -Wall -Wextra.
- Tried in the editor: conflicts with Replace and Keep Both, a new target folder, cancel at 19 % (nothing left behind), 2,000 pictures, 3,000 models.
- Measured (Release, files in memory, not on a real disk): 2,000 files of 20 KB: list 27 ms, copy 63 ms, finish 14 ms. 3,000 models of 52 KB, whose texts are rewritten: list 333 ms, copy 414 ms, finish 21 ms, list again 824 ms.
- Not tried: a real drag on Wayland or X11, MSVC, replacing files with unsaved values in the editor.

## Open
The real drag from a file manager: file into a folder of the browser, and into the viewport.
