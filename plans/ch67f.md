# Ch 67f: Never Losing Work

Status: done

## Goal
The editor can crash, the game can be built again, and somebody else can change the scene file, and the user loses at most a few seconds. The idea to keep: **the text of Ch 67e, kept at the right moment, solves all three.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | How far does automatic saving go? | User: recovery only. One file per project in the user folder, never over the scene file | Older versions are the job of Git |
| 2 | A new build of the game | User: here and not in Ch 68b. What is not saved survives it | First use of the text besides saving |
| 3 | The scene file changes on the disk | User: without unsaved changes, load it at once. With some, ask: Load the File or Keep Mine | Prefabs and materials follow their files already |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| 4 | Recovery file | `recovery/<project>-<hash of the project folder>.json` in the user folder. Path of the scene and its text. The age comes from the time of the file, so no time in it. Written with `FieldFile`, as the layouts are. `WriteJson()` writes a second file and renames it, so a crash while writing leaves the old one |
| 5 | When is it written? | If the text is different from the saved one and from the last recovery. Preferences: on or off, and seconds between two writes, 10 by default |
| 6 | When is it deleted? | As soon as the scene is the same as the saved one: after Save, Don't Save, or undoing. Only a file that this editor has written or asked about. So a file at the start means that the editor did not end normally |
| 7 | At the start | The question comes over the first scene: Restore or Discard, with the name and the time. Nothing is written before the answer. A restored scene counts as not saved |
| 8 | New build | `Application::KeepScene()` is asked before the old game goes. It returns the text to go on with, or nothing for the file as before. The editor returns a text only if something is not saved, or if the scene has no file |
| 9 | What does the star compare with after a restored scene? | With nothing: `SceneDocument::MarkUnsaved()`, so it stays until the next save. The same for Keep Mine. Reading the scene file for this would be more exact, but an entity without an ID gets a new one each time it is read, so the texts can differ without a reason |
| 10 | Order at a new build | `GameLibrary::ReloadChanged()` takes a function that it calls before the old game goes. The editor also writes the recovery there, before the new code runs for the first time |
| 11 | A scene that cannot be saved, at a new build | It comes from its file, and a message says that the changes are lost and why |
| 12 | Popups | Recovery and outside change need an answer: no Escape. If another popup is open, they wait. If the question for closing replaces them, they come back |

## Review
1. **Always going on with the text would lose data.** A programmer renames a field, builds, renames it back and builds again: the text has the default values by then, the file still has the real ones. So a scene without changes comes from its file, decision 8.
2. The own Save also changes the file on the disk. `FileWatch` needs a new `Add()` after it, or the editor would load what it has just written.
3. A scene that cannot be saved (Ch 67e, decision 6) has no recovery either. The menu bar says so.
4. Two editors with the same project share one recovery file. The second one would ask about the work of the first. Named as a limit.
5. After an exception in the game code, the recovery file still has the state from a few seconds before. It is not written again in `OnDestroy()`: the behaviours have ended by then, and the scene may be damaged.

Check against the code of Ch 67e:

6. **After a new build or a recovery, the scene would count as saved.** `OnSceneLoaded()` calls `MarkSaved()`. The star would vanish and the recovery file with it. Decision 9.
7. **A new scene without a file would become empty after a build.** It has no star and no path, so decision 8 as it was gave neither a text nor a file. Changed in decision 8.
8. **A text of a scene with a missing prefab has lost the copies of it.** Loaded again, nothing is missing any more, and Save would delete them from the file. So decision 11, until Ch 69b.
9. **Two folders with a project of the same name** (a second clone) would offer each other's scenes, and Save would write one over the other. The hash in decision 4 solves this. `Paths` alone knows only the name.
10. **`OnDestroy()` also runs after an exception.** Deleting the recovery there would delete it when it is needed. It is deleted where `CanQuit()` says yes.
11. **Git writes files again with the same contents.** The contents of the file are compared with those from the last time first. If they are equal, nothing happens. A file that cannot be read (conflict marks) gives a message, and the open scene stays.
12. The scene file can be newer than the recovery, after a `git pull` for example. The question says so, because Restore and then Save would write over it.
13. A new build of an untitled scene sets the viewport to the camera of the scene (Ch 67b rule for an empty path). It has to stay where it is.
14. `WriteJson()` protects against a crash of the program, not against a power failure: the system may not have written the file yet. A limit.
15. Two editors with the same folder: the second one asks about the work of the first one, and Discard deletes it. A limit, as before.

Found while building it:

16. A project without a first scene had a star and asked at the end, since Ch 67e: nobody had called `MarkSaved()`. With the recovery, it would also have reported a crash. Fixed in the constructor of `SceneFiles`, in Ch 67e.
17. The file watch must go on when the same scene is loaded again. A `git pull` changes the scene and the code, and the build that follows would otherwise hide the change of the scene.
18. While the question about the file waits, the editor does not close and Save does nothing. Otherwise the popup for closing would offer a Save over the changes of somebody else.

## Results
- 284 tests (6 new) pass: Linux Release and Debug, Windows build with Clang in Wine
- A program that writes the recovery without a pause (400 entities) was killed 300 times with SIGKILL. Each time, the file was complete
- Editor driven: crash and Restore, Discard, closing without an answer, outside change with and without own changes, broken scene file, new build with a changed, a new and a faulty scene, a game that aborts in `VP_GAME()`, Don't Save, project without a first scene
- Not tried: MSVC, a real Windows, a power failure, two editors at the same time

## Left out
Older versions of a scene. A scene file that somebody deletes: Save writes it again.

## Work
Engine: `Application.h`, `Engine.cpp`, `GameLibrary.{h,cpp}`. Editor: `Core/Recovery.{h,cpp}`, `SceneDocument`, `SceneFiles`, `ViewportPanel`, `EditorApp`, preferences.
Tests: file written and deleted at the right moment, round trip, broken recovery file, outside change with and without own changes, reload with the test game.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| recovery | Restore or Discard at the start | Editor ended with `kill -9` after a change |
| outside | Load the File or Keep Mine | Scene file changed by a script |

## To try
- Ending the program at any moment, many times: is the recovery file always complete?
- A recovery whose prefab has changed in the meantime


## Open
Nothing.
