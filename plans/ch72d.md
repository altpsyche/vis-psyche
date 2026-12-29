# Ch 72d: Changing Files

Status: done

## Goal
You make folders, rename, move, duplicate and delete files in the asset browser, and everything that names them is repaired. You can ask who uses a file, find files that nobody uses, and repair names that no file has any more.

Idea to keep: **renaming a file is easy. Finding everybody who knows its old name is the work.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Size | User: two chapters. 72d changes files, 72e imports them. Materials become 72f, projects 72g | Import has problems of its own |
| 2 | Undo | User: the history stays, and its paths are repaired. A rename is no step, you rename back | Another program can have changed the files since |
| 3 | Delete | User: list of users, trash of the system, delete anyway, or another file of the same kind instead | Unreal does the same |
| 4 | Extras | User: duplicate, filter for unused files, lines of the game code among the users, show in the file manager | |
| 5 | Asking | User: before other files are changed, with the list of them. Option "Ask Before Changing Other Files", on | No undo |
| 6 | Missing files | User: a filter shows names that are used but have no file. Use Another File repairs all users | Same code as a rename |
| 7 | Where users are shown | User: a line in the tooltip, and a window with the list, whose lines show the file in the browser | |
| A | What an asset is called | Its path, as decided in Ch 56. No IDs in files next to it | That chapter gives the reasons |
| B | How files are repaired | In their text: a string between quotes that is the old path, with or without a part such as `#mesh/0`. The rest of the file stays as it is, also what we do not know | Small diffs in git. `AssetFiles` reads in the same way |
| C | Which files | `.scene`, `.prefab`, `.material`, `.json` in assets, `.gltf` (relative `uri`, with %20), and `startScene` in the project file | |
| D | Open scene | Its text, the saved text, all steps of the history, and unsaved values of materials get the new path. Then the scene is loaded from its text, as after an undo. It stays unsaved if it was unsaved, and other changes in it are not written | The history knows only texts |
| E | Loaded assets | New `Assets::Rename()`: the same objects get new IDs. Models are not loaded again. Prefabs are read again | Without it, a changed material would write its old file again |
| F | One action, many files | Folders and several selected files are one list of old and new paths, applied at once | Otherwise a folder would write the same scene many times |
| G | Order | Check everything first (names, existing files, files that cannot be written). Then move, then write, each file under another name first. If moving fails, move back | |
| H | While the game plays | Not possible, with the reason in the tooltip | As for all changes since Ch 71f |
| I | Keys | F2, Delete and Ctrl+D belong to the panel with the focus. Drag to a folder in the list, in the tree or in the way on top moves | Today they always act on entities |
| J | Open scene deleted | It stays open as a scene without a file | Nothing is lost |
| K | Places of the user | Favorites, the way, angles of pictures and cameras of scenes follow the file | |
| L | Trash | Linux: the folder of the desktop standard. Windows: `SHFileOperationW`. No trash there: the question says that the file is gone for good | |
| M | File manager | `Platform_OpenInShellFn` of ImGui opens the folder | Works on every system |
| N | Unused | Everything that no scene, prefab, material, glTF file, JSON file or project file names. Scenes never count. A line in the code counts as a use | The window says that code can also put a path together |

## Review
- **Keys are the trap.** `RunShortcuts()` runs a command whichever panel has the focus. With an asset selected and an entity too, Delete would delete the entity.
- **Differences of the history do not survive a replacement.** Each step has only a position and a piece of text. So all texts are rebuilt from the first to the last step, changed, and compared again.
- **Files of a step.** Undoing "Saved lamp.prefab" deletes that file. Its path in the step has to change too, or undo looks for the old name.
- **We are the ones who write.** The watch of the scene file and `Assets` would report our own changes as somebody else's. Both start again with the new time.
- **Another file instead can make a circle:** delete B, which A uses, and choose A. Refused if a user of the old file is behind the new one.
- **Parts of a model.** The other model may not have `#mesh/3`. Then a pink cube stays, and the question says so before.
- **Only another case.** `Brick` to `brick` exists already on Windows, because it is the same file. `fs::equivalent()` decides.
- **A folder into itself** is refused.
- **A `.gltf` that moves alone** needs new `uri` texts for its data and textures. If its whole folder moves, they stay the same. So the new text is calculated for each one, and only written if it is different.
- **A `.glb` that names files outside** is not changed. Limit, as in Ch 72c.
- **Pictures** of the file and of all its users are made again, because their names contain the path. Those that were written by us now are kept only after the next start (rule of Ch 72c).
- **Names in the code** cannot be repaired. The question shows file and line.
- **A crash between moving and writing** leaves files with old names. The filter for missing files finds and repairs them.
- `Paths` keeps the first scene in memory, so it has to follow too.
- **Answers must be new.** The tooltip can show what a thread has found a second ago. Before an action, the files are read again.

## Left out
- Importing (72e). Creating materials and scenes in the browser (72f)
- Cut and paste of files, renaming several files with a pattern
- Undo of a rename (user)

## Work
Engine: `Assets::Rename()`, `Paths` with the project file and another first scene.
Editor core (without a window, tested): `AssetUsers` (who uses what, unused, missing, lines of the code), `FileChanges` (list of old and new paths, faults, new texts, carrying out), `Trash`, `AssetFiles` with replacing, `History::Rename()`, `SceneDocument`, `Recovery`, `BrowserPlaces`, `PreviewAngles`, `ViewportPanel`.
Editor window: `AssetPanel` (menu, keys, name on the tile, targets for a drag, filters), a class for the questions and the window of users, `SceneFiles`, `EntityCommands` for the keys.

Steps in the chapter:
1. Who uses this? The other direction of Ch 72c, in a thread, with the window
2. Replacing a path in a text, for our files and for glTF
3. A list of changes: checking, moving, writing, with tests in a temporary folder
4. The open scene, loaded assets and the history follow
5. New folder, rename and duplicate in the browser, with the keys
6. Moving by dragging
7. Deleting: trash, and another file instead
8. Unused and missing files, lines of the game code, the file manager

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 72d-users | Window with the users of a texture, also a line of code | Capture |
| 72d-rename | Name of a tile while it is written | Capture |
| 72d-question | Question before a rename, with the files that change | Capture |
| 72d-move | A file on its way to a folder in the tree | Capture |
| 72d-delete | Question with users, and another file chosen | Capture |
| 72d-missing | Filter for missing files, pink object in the viewport | Capture, before and after the repair |

## To try
- Search for users in a project with 36,000 files: decides how often the thread may look
- Rename with 200 steps in the history of the street: time for rebuilding, goal below 0.1 s
- A duplicated prefab next to the original in one scene: do the parts keep different IDs?
- Trash in Wine, and on a second drive under Linux
- Rename a texture used by a `.gltf`, and a folder with a `.gltf`

## Roadmap lines that change
72d split, 72e Importing Files is new, Materials and New Assets 72f, Creating and Opening Projects 72g. Both notes of 72d are done. Ch 73b can use the search for unused files. Ch 79: `Assets::Rename()` while a file is still loading.

## Open
None.

## Results (finished 2026-12-29)

Tests: 496 of 496 in Release and Debug on Linux, 495 of 495 with clang-cl in Wine. No warnings from our own code with `-Wall -Wextra`.

| Measured (Release) | Time |
|---|---|
| Search for users in 36,000 files, first time | 160 ms, in a thread |
| The same search again | 55 ms |
| Unused files / missing files | 8 ms / 4 ms |
| Rename a folder there, 1,050 files name something in it | 125 ms to plan, 12 ms to write |
| `History::Rename()` with 200 steps of the street scene (20 KB of text) | 7 ms |
| Rename a material in the Sandbox | 10 ms to search, 6 ms to change |

Tried: a duplicated prefab next to its original keeps different part IDs. The trash on another drive works. In Wine, a file goes into the trash of the host; a folder was gone, but not found there. Not tried on a real Windows.

### Faults found while trying it (for "Common Pitfalls")

| Symptom | Cause | Fix |
|---|---|---|
| The question about a deleted file closes at once | The question about entities has the same title, and popups with the same title are one popup | A title of its own |
| The message about a bad name never shows | The Enter that ends the text field also presses OK in the new popup | No keys while `IsWindowAppearing()` |
| The renamed file is not selected any more | The text field takes the focus, and the multi-selection sees a move to another item | No requests while a name is typed |
| "Use Another File" makes the open scene lose its file | The rule "load it again" for models also met the scene | Only for models |
| `no member named 'ReplaceFileW'` on Windows | `windows.h` has a macro `ReplaceFile` | The callback is `UseAnotherFile` |

### Limits to name in the chapter

- Only the open project file follows a scene. Another `.vizproject` in the same folder, such as `Many.vizproject`, keeps the old name.
- The editor shows lines of code but does not change them.

### Found while checking the book

- `ProjectWatch::Refresh()` was already declared in Chapter 72, where nothing called it. It is now introduced in Step 5 of this chapter. The engine is unchanged.
