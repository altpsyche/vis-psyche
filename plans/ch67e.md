# Ch 67e: Scene Documents

Status: done

## Goal
The reader can make a new scene in the editor, open another one, change it, and save it under its own or a new name. The editor shows that something is not saved, and asks before it gets lost. The idea to keep: **a scene is a text. If we have the text in memory, "is something not saved?" is a comparison of two texts.**

Ch 67f (Never Losing Work) follows with automatic saving, recovery, a new build of the game, and files that change from outside. See `plans/ch67f.md`.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | What can the reader change? | User: a command "Move the Camera of the Scene Here": the active camera gets the place of the editor camera | One real change, small, and useful for good. Tree and inspector are Ch 69 and 70 |
| 2 | How is a file chosen? | User: a popup of our own. Open lists all scenes of the project with a search field, Save As asks for folder and name inside `assets` | No new dependency, and a wrong place is impossible. Ch 68b decides how a project anywhere on the disk is chosen |
| 3 | What is in a new scene? | User: a camera, a sun, and an `Environment` with the computed sky (Ch 58c) | Needs no files, so it works in each project. An empty scene is black |
| 4 | How does the editor know that something is not saved? | User: it compares the text of the scene with the text of the last save | Undoing back to the saved state is clean again, as in Godot, and no later tool can forget to report a change |
| 5 | Changed parts of a prefab copy | User: a chapter of its own, 69b, before the inspector. Here, the camera command refuses a camera that is a part, and says why | Needs a new file format and a new update of copies |
| 6 | Scenes that cannot be saved | User: one format. The text is what the file would contain. If the scene cannot be saved, the menu bar says why, and Save is off. Ch 69b removes the reason | The values of a copy without its prefab file are lost at loading already, so a text of them would damage the scene later |
| 7 | One chapter or two? | User: two, 67e and 67f | Each has one idea |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| 8 | Text | `SceneFile.h` gets `std::string WriteSceneText(Scene&)`, `bool ReadSceneText(const std::string& text, const std::string& name, Scene&)` and `std::string CheckScene(const Scene&)`, which says why the scene cannot be saved, or nothing. `SaveScene()` and `LoadScene()` use them and behave as before. `WriteSceneText()` does not check, so that the comparison also works for a scene that cannot be saved |
| 9 | The scene of the runtime | `SceneRuntime::RestoreScene(text, path)` is a request like `SwitchScene()`, loaded at the same point of the frame and followed by the same `OnSceneLoaded()`. The last request counts. `SetScenePath()` is for Save As |
| 10 | New | `MakeNewScene(Scene&)` in `EditorCore` fills a scene of its own. Its text goes to `RestoreScene()` with an empty path. So there is only one way for a scene to come in |
| 11 | Closing | `Application::CanQuit()`, true by default. The engine asks it for the button of the window and for `Quit()`. After a no, it takes back the close flag of GLFW and goes on. The Sandbox and the player do not notice it |
| 12 | Question | One popup for New, Open and Quit: Save, Don't Save, Cancel. It keeps what comes afterwards as a function. Save of a scene without a name opens Save As first, and Cancel there cancels everything. If the scene cannot be saved, Save is off and the reason is in the popup |
| 13 | When does it compare? | Exactly, before each question. For the mark, after input, when no widget is active and the camera does not fly, at most twice per second. Measured: 0.3 ms, or 11 ms with 6000 entities, so not in each frame |
| 14 | Save As on an existing file | The button says "Replace" instead of "Save". The names follow the rules of Ch 67d. The project file and the start scene do not change |
| 15 | Where is the mark? | In the title of the window, `street* - Sandbox - VizPsyche Editor`, and at the right end of the menu bar, because a window has no title in full screen and on some Wayland systems. `GLFWManager::SetTitle()` is new |
| 16 | A file that cannot be loaded | The old scene stays, as in Ch 65. The editor asked for a path and `OnSceneLoaded()` did not come, so a popup says it |
| 17 | Keys | Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S, all changeable (Ch 67c). No command runs while a popup is open |

## Measured (Release, 2026-12-28)
| Scene | Writing the text |
|---|---|
| Sandbox, 17 KB | 0.3 ms |
| Street, 19 KB | 0.2 to 0.5 ms |
| Sandbox with 6000 more small entities, 2.7 MB | 11 ms |

The time includes writing the file, so it is an upper limit. The text is the same after 200 frames with a stopped game, and after loading it again. It is not the same as the file, because people have edited those by hand. So the text to compare with is written right after loading.

## Review
1. **The roadmap asked for a second kind of text that also keeps scenes with a missing prefab. That would be a trap.** `ReadDifferences()` drops the values of a component that the prefab does not have, and a missing prefab has none. After "Restore", repairing the prefab and "Save", they would be gone from the scene file. Went back to the user: decision 6.
2. **A build of the game that does not start can leave an empty scene with a valid path.** `Engine::Run()` loads the scene again only if `IsLoaded()`. With Save in the editor, that would write an empty scene over the file. The engine now loads the scene in both cases: unknown components are kept as text (Ch 59).
3. `ImGui::Shortcut()` with `RouteGlobal` probably also works behind a modal popup. Then Ctrl+N during the question would start a second one. Hence decision 17. To try.
4. A change of a prefab file can change the text of the scene, although nobody touched it, because the own values of a copy are written relative to the prefab. The mark is right then: saving would write something else.
5. The viewport does nothing in `OnSceneLoaded()` if the path is the same (Ch 67b). Two new scenes in a row both have an empty path, so the camera would stay. Needs its own rule.
6. Moving the camera twice to the same view must give the same text. `Transform::FromMatrix()` may change a last digit. Only position and rotation are set, the scale stays. To try.
7. A new scene has new IDs, because code makes it. A template file would give each new scene the same ones.
8. Save As keeps the IDs in both files. They only have to be unique inside a scene (Ch 59).

## Left out
- Several open scenes in tabs. The runtime has one scene (Ch 65)
- A list of the last scenes. Open shows all scenes of the project
- Materials: the editor cannot change them before Ch 72b
- Renaming and deleting scenes, and creating folders: Ch 72
- Changed parts of a copy, and scenes with a missing prefab: Ch 69b
- Until Ch 67f: a crash, and a new build of the game, lose what is not saved. The chapter names both

## Work
Engine: `SceneFile.{h,cpp}`, `SceneRuntime.{h,cpp}`, `Application.h`, `Engine.cpp`, `GLFWManager.{h,cpp}`.
Editor: `Core/SceneDocument.{h,cpp}` (saved text, path, comparison, reason; no UI), `Core/NewScene.{h,cpp}`, `Core/SceneList.{h,cpp}` (all `.scene` files below `assets`), `Panels/ScenePopups.{h,cpp}` (Open, Save As, question, message), `EditorApp`, `ViewportPanel` (camera command).

Steps of the chapter:
1. A scene as text, and a file is only one place for it
2. The runtime takes a text
3. The document: what is saved, and what is different
4. Move the camera of the scene, and the mark appears
5. Save, and why it can refuse
6. New
7. Open and Save As
8. The question, and an application that may refuse to quit

Tests: text round trip, scenes that cannot be saved, `RestoreScene()`, the order of two requests, document clean and changed and clean again, new scene, list of scenes, names for Save As. `CanQuit()` needs a window, so it is tried in the program.

Roadmap:
- Row 67e: without automatic saving and recovery. New rows 67f and 69b
- The notes of Ch 67e go away. One goes to Ch 69b: it also keeps the entry of a missing prefab, so that `CheckScene()` has nothing left to refuse
- The note "values that differ at the parts of a copy" moves from Ch 70 to 69b
- Ch 68b: "without losing changes" is done in Ch 67f
- Ch 68c: Play refuses a scene that cannot be saved, until Ch 69b

## Images
| Name | Shows | How it is taken |
|---|---|---|
| changed | The menu bar with the mark, the camera of the scene moved | Editor, street scene |
| question | Save, Don't Save, Cancel | Ctrl+N after the change |
| new | A new scene with sun and sky | Ctrl+N |
| open | The list of scenes with a search text | Ctrl+O |
| saveas | Folder and name, with "Replace" | Ctrl+Shift+S with an existing name |
| refused | The reason in the menu bar | A scene whose prefab file was renamed |

## To try
- Shortcuts behind a popup (review 3), the same view twice (review 6)
- Closing with the button of the window on Wayland, X11 and in Wine, also while the editor idles
- Whether the comparison is visible as a hitch with 6000 entities

## Results (code)
- All 278 tests pass on Linux in Release and Debug, and in the Windows build in Wine. 7 of them are new.
- The class for menu, popups and mark is `SceneFiles`, next to `Layouts`, and not `Panels/ScenePopups`. New scene and lists are in `Core/SceneDocument`.
- **The editor must not include `GLFWManager.h`**, because it does not link GLFW. On Linux, the GLFW of the system hid the mistake, and only the Windows build failed. So the title goes through `Engine::SetTitle()`.
- Review 2 tried: a game whose start throws after a reload, and then also in its old version. The scene is loaded again, and Save writes all 26 entities.
- Review 3 tried: without the check, Ctrl+O replaces the question. Decision 17 is needed.
- Review 6 tried: the same view twice gives the same text, also below a turned and scaled parent.
- Closing works with a real message of the window system on X11, while the editor idles, and in Wine with the flag of GLFW. Not tried: the button of a real Wayland window.
- "Cannot be saved" is in the menu bar, and the reason in its tooltip, because the text is too long for the bar. Save shows the reason in a popup.
- The first save of a scene that somebody wrote by hand changes more lines than the user did: angles get another last digit, and copies leave out what is the same as in the prefab (Ch 58, 60).
- Not tried: the hitch with 6000 entities, MSVC, a real Windows.

## Results (chapter)
- 7 steps instead of 8. Each one compiles and passes the tests in the tree of the reader. Replay: 3442 instructions exact, no differences.
- Six pictures. The one for "refused" uses a link to a prefab that does not exist, and the check in the chapter does the same.
- Not tried: the three exercises, PDF, HTML and EPUB.

## Open
Nothing.
