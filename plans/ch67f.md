# Ch 67f: Never Losing Work

Status: grilling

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
| 4 | Recovery file | Path of the scene, time, and its text, written with `FieldFile`, as the layouts are. `WriteJson()` writes a second file and renames it, so a crash while writing leaves the old one |
| 5 | When is it written? | If the text is different from the saved one and from the last recovery. Preferences: on or off, and seconds between two writes, 10 by default |
| 6 | When is it deleted? | As soon as the scene is the same as the saved one: after Save, Don't Save, or undoing. So a file at the start means that the editor did not end normally |
| 7 | At the start | The question comes over the first scene: Restore or Discard, with the name and the time. Nothing is written before the answer. A restored scene counts as not saved |
| 8 | New build | `Application::KeepScene()` is asked before the old game goes. It returns the text to go on with, or nothing for the file as before. The editor returns a text only if something is not saved |

## Review
1. **Always going on with the text would lose data.** A programmer renames a field, builds, renames it back and builds again: the text has the default values by then, the file still has the real ones. So a scene without changes comes from its file, decision 8.
2. The own Save also changes the file on the disk. `FileWatch` needs a new `Add()` after it, or the editor would load what it has just written.
3. A scene that cannot be saved (Ch 67e, decision 6) has no recovery either. The menu bar says so.
4. Two editors with the same project share one recovery file. The second one would ask about the work of the first. Named as a limit.
5. After an exception in the game code, the recovery file still has the state from a few seconds before. It is not written again in `OnDestroy()`: the behaviours have ended by then, and the scene may be damaged.

## Left out
Older versions of a scene. Two projects with the same name share a recovery file, as they share a user folder (Ch 55).

## Work
Engine: `Application.h`, `Engine.cpp`. Editor: `Core/Recovery.{h,cpp}`, `SceneDocument`, `ScenePopups`, `EditorApp`, preferences.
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
A short check against the code of Ch 67e, when it exists.
