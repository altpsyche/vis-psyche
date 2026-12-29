# Ch 71f: Play Mode

Status: done

## Goal
You press F5 in the editor and the scene runs: cars drive, lamps flicker, coroutines go on. You hold it, go on one step at a time, slow it down, look at every value in the inspector and change it. When you stop, the scene is exactly what it was before, including undo. An error in the code of the game does not end the editor any more.

Idea to keep: **the scene is played, not a copy of it. Its text is the way back.**

The game is seen through the camera of the editor, as with Simulate in Unreal. Chapter 71g adds the game view and its input.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | One or two chapters | User: two. 71f: play, hold, step, stop. 71g: the game view and its input | Two separate ideas |
| 2 | Where the game is shown (71g) | User: a panel of its own, first a tab next to the viewport | As in Unity. A hidden tab is not drawn |
| 3 | Changes while playing | User: lost at the stop, but a command keeps those of the selected entities, as one undo step | As key K in Unreal |
| 4 | A new build while playing | User: play from the start again. Options: stop, or wait for the stop | |
| 5 | An error in the game | User: freeze, then only Stop is possible. Option: stop at once | The state of the error stays visible |
| 6 | Static values | User: the library is loaded fresh, with an option to switch it off | Same behaviour as in the player |
| 7 | Extras | User: speed, play from the first scene, colored frame, clear the console | |
| A | When the library is loaded fresh | At the **stop**, not at the start | Before the first play it is fresh anyway. So play starts at once, and what the game has set in the renderer is gone too. The wait is at the stop, see Results |
| B | Hold is not the pause of the game | `GameClock` gets `SetHeld()`, `StepHeld()` and `SetSpeed()`, which the game cannot see. While held, the runtime is not running | DuckDuckRun shows its own text when the clock is paused. A pause also still runs all systems, with a time of 0 |
| C | One step | One frame with exactly `GameClock::StepTime` | One fixed step and one update |
| D | Start | `SetRunning(true)` with a new `GameClock`. Nothing is loaded | The scene is the text already. Nothing flickers, and the selection stays |
| E | Play from the first scene | The runtime switches to `Paths::GetStartScene()`, and the game starts when it is there. If it cannot be loaded, nothing starts | |
| F | Commands while playing | Edit entities: yes. Not possible: New, Open, Save, Save As, Undo, Redo, Save as Prefab, Apply | These write files or belong to the text from before the start |
| G | Unsaved work | The crash copy is written once at the start. Star, history, crash copy and the watch of the scene file stand still until the stop | |
| H | Materials | At the stop, all go back to their files, then the unsaved values from before the start are read | Roadmap |
| I | Keep Changes | Takes the values of all registered components of the selected entities, by ID, at the moment of the command. Applied after the stop, as one step of the history. Not deleted or new entities, and not materials | Through the text of components (Ch 70). So it works for parts of prefab copies too |
| J | Errors in the engine | `Engine::CallGame()` runs a piece of the game and catches. New `Application::OnGameFault(text)`: returns false by default, and then the program ends as before | The player does not change |
| K | What the message says | The runtime adds the class of the behaviour and the name of the entity, or the name of the system | |
| L | Quit() in the game | Stops play mode only. Closing the editor stops first, then asks about unsaved work as always | |
| M | Keys | F5 play, F8 stop, F9 hold and go on, F10 one step. Shift+F5 plays the first scene. All can be changed | F5 and F8 as in Godot. Escape belongs to the game |
| N | Buttons | Play, Hold, Step, Stop and speed in the middle of the menu bar | As in Unity |
| O | Speed | 0.1 to 4, until the editor is closed. Not saved | Nobody should find a slow game a day later |
| P | Systems with `RunWhenStopped` | They run in the editor as before | The author asks for it, as with `ExecuteAlways` in Unity |

## Review
Each point was checked against the code.
- **The path changes during play.** DuckDuckRun switches to level 2. `KeepScene()`, the camera places, the hidden entities and the history all read `GetScenePath()`. Play mode keeps the path from the start, and nothing is saved under the path of the game.
- **Star after the stop.** Today, a scene that comes back from a text counts as unsaved, and its saved text is forgotten. After a stop, the saved text must stay, so that undoing leads to a clean scene. If the scene was clean before and the new build has new fields, it is clean again.
- **An error in `OnDestroy()` during the stop.** The library path already handles it (`Close()` calls twice). Without a fresh library, `RestoreScene()` has lost its text after the exception, so the editor has to ask again. Test.
- **An error in a menu.** Deleting an entity calls `OnDestroy()` in the middle of an ImGui frame. These calls go through `Engine::CallGame()` too.
- **ImGui after an error.** A behaviour can throw between `StartOverlay()` and `EndWindow()`. ImGui 1.92.8 has functions to store and recover its state. To try.
- **Error in a fixed step.** `EndSteps()` of the actions and of `DebugDraw`, and `CPUTimer::End()`, must still run, so `CallGame()` goes around the inner part only.
- **Exceptions belong to the library.** The text is copied and the exception is gone before anything is unloaded, as in Ch 66e.
- **Held time.** `GetUnscaledDelta()` is slowed down and held too, because game menus use it. The camera of the editor uses the real time of the engine instead.
- **Speed 4** means up to four times as many fixed steps per frame, so a slow scene gets slower.
- **Slow down when idle** (Ch 67c): a running game counts as busy, a held one does not.
- **Input.** ImGui blocks keys and mouse today, but not a gamepad. To try whether W can reach the game when no panel has the focus. If the game captures the cursor, the editor frees it at once until Ch 71g.
- **Not caught:** a crash and an endless loop. The crash copy from the start is there for them.
- **Rejected:** loading the library at the start (slower start, same result), a second scene (roadmap), keeping the values as a change of the JSON text (a prefab copy stores all parts in one entry, so one part could not be kept alone).

## Results
- Code is done. 452 tests with 17,070 assertions pass in Release and Debug. 14 of them are new.
- **A stop takes about 230 ms in level 3 of DuckDuckRun** (224 to 235, three stops), and 6 to 8 ms in a small project. The 20 ms of this plan were wrong: unloading the library empties the scene, so its models and textures are loaded again. Without "Fresh Library", or without a game library, they stay. Not measured on its own.
- **Found:** ImGui does not always want the keyboard, for example after a popup has closed. The keys of the editor would then also move the duck. While the game plays, the editor asks for all keys itself.
- **Found:** the toolbar ignored that a command is not possible. Its buttons are gray now, also Drop from Ch 71e.
- ImGui recovers after an exception between `StartOverlay()` and `EndWindow()`. It writes one line into the output of the terminal.
- Keep Changes of the duck also keeps the angle to which the game had turned it. As decided.
- Tried in the hidden display: play, hold, step, stop, first scene, exception in `OnUpdate()` and in `OnDestroy()`, deleting an entity whose `OnDestroy()` throws, `Quit()` in the game, quitting the editor during play, a new build during play, Keep Changes.
- **Not tried:** Windows, a gamepad, a game that captures the cursor, moving an object with smooth motion while held, a real crash during play.

## Left out
- Game view, keys and mouse for the game, captured cursor, place of the overlay text: Ch 71g
- Undo while playing. Keeping materials, new and deleted entities
- Continuing after an error

## Work
Engine: `GameClock` (held, step, speed), `SceneRuntime.cpp` (who has thrown), `GameLibrary::LoadAgain()`, `Engine` (`CallGame()`, `ReloadGame()`), `Application` (`OnGameFault()`, `CanReloadGame()`).
Editor: new `Core/PlayMode.{h,cpp}` (states Editing, Starting, Playing, Held, Broken, Stopping; text, path, materials, selection, kept values; options), `SceneFiles`, `EditorApp`, `Commands`, `EntityCommands`, `InspectorPanel`, `ViewportPanel`, `ConsolePanel`, `Theme`, `Icons`. Tests: `PlayModeTests.cpp`, additions for clock and library.

Steps of the chapter:
1. The clock: held, step and speed
2. Errors: who has thrown, `CallGame()`, `OnGameFault()`
3. Loading the library again
4. `PlayMode`: start and stop, the text and the materials
5. What stands still: star, history, crash copy, file watch, commands
6. Buttons, keys, frame, options
7. Hold, step, speed, first scene, new builds
8. Keep Changes

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 71f-before | Lanes of DuckDuckRun are empty | Editor, level 3 |
| 71f-play | Cars drive and are in the tree, frame and buttons | F5 |
| 71f-held | Held, inspector shows a car | F9 |
| 71f-step | Next to it after some steps | F10 |
| 71f-fault | Frozen game, console names behaviour and entity | A behaviour that throws |
| 71f-stop | The scene as before, history unchanged | F8 |
| 71f-keep | A kept value and its step in the history | Keep Changes, F8 |
| 71f-options | Options in the preferences | |

## To try
- Time of a stop in DuckDuckRun and in the street, against 20 ms
- Recovering ImGui after an error between two calls
- Editing the place of an object with smooth motion while held
- 50 plays in a row: memory, copies of the library, number of entities

## Roadmap
- Row 71f loses the game view. New row 71g: Game View, with the notes on dock space, overlay, cursor and actions
- Note on errors: freeze instead of stop. Note on `RunWhenStopped`: gone
- Ch 77 depends on 71g for the cursor. Number of planned chapters: one more

## Open
None.

## Found while taking the pictures
- After a stop, the viewport had no icons. The engine makes a new renderer when a library is loaded again, and `ViewportPanel::UpdateIcons()` made its image only for new letters. The fault is from Chapter 71b, where a new build of the game shows it too. Fixed there, in the book and in the engine.
- 30 plays in a row in level 3: a stop takes 212 to 218 ms, memory stays at 280 MB, 244 entities each time. Without a fresh library 8 to 11 ms.
- A new build after an exception starts the game again: tried with a real build.
- Still not tried: Windows, a gamepad, a game that captures the cursor, a real crash during play.
