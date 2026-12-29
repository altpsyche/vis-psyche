# Ch 72f: File Dialog

Status: done

Belongs together with [ch72e](ch72e.md). Both are built, written and delivered at once.

## Goal
"Import..." opens a file dialog that the editor draws itself. The editor remembers where an imported file came from, and "Import Again" takes the newest version.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Dialog | User: our own, with folders, places, a filter and several files | The engine cannot open the one of the system. Ch 72h needs it to open a project |
| 2 | Importing again | User: remembered in the user folder, with a command. Not automatic | A path of one computer means nothing on another |

Decided without a question:
- The dialog knows nothing about importing. It gets a filter and gives back paths.
- Places: Home, Downloads, Documents, Desktop, the drives on Windows, the last folders. On Linux from `user-dirs.dirs`, because the folders have other names in other languages.
- The folder is read in a thread, because a network drive can be slow.
- A path can be typed. Hidden files are an option. Sorting by name, time and size.
- Importing again uses the list of Ch 72e with "from" and "to" already known, so renamed textures keep their new names. It works for one or several files. Without a source, the command is grey and says why.
- The sources follow a rename (Ch 72d), like the angles of the pictures.

## Left out
Pictures of files in the dialog, creating or deleting files in it, watching the sources.

## Work
Editor: `Core/FolderList` (new), `Panels/FileDialog` (new), `Core/ImportSources` (new), `ImportWindow`, `FileCommands`, `EditorApp`. `Tests/src/FileImportTests.cpp`.

Steps: 1 what is in a folder, 2 places, 3 the dialog, 4 the menu entry, 5 where a file came from, 6 importing again.

## Images
| Name | Shows |
|---|---|
| 72f-dialog | The dialog with places, filter and several chosen files |
| 72f-again | The menu of a file with Import Again |
| 72f-old, 72f-new | The board in the scene, before and after Import Again |

The dialog is captured in a folder made for the picture, not in the home folder of a real person.

## Roadmap
72e Importing Files, 72f File Dialog, Materials and New Assets 72g, Creating and Opening Projects 72h. All notes "Ch 72f" and "Ch 72g" move by one letter. Chapter 72d calls no chapter after 72e, so its text stays.

## Results
- `FormatSize()` is in `FolderList`, so the dialog does not need the import.
- One source can have several files. Those next to the chosen file belong to it.
- Import Again asks only if a file is missing or has unsaved values. If nothing is different, a message says so.
- Tried in the editor: places, going into folders, two files with Ctrl, Escape, last folders, Import Again with a changed texture (the open scene shows it) and with a texture that was missing before, and with a source that is gone (the window says "Not found").
- A folder with 10,000 files: reading 29 ms, sorting 4 ms (in memory).
- Limits: a source that has moved cannot be pointed to again, except by importing it once more into the same folder. A network drive that hangs delays quitting, because the thread has to end.
- Not tried: the dialog on Windows. Only its functions ran in the tests in Wine.

## Open
Nothing.
