# Ch 71g: Game View

Status: done

## Goal
You press F5 and play. A second panel shows the picture of the game's own camera, and the game gets keys, mouse and cursor there. Shift+F1 gives them back to the editor while the game goes on. The picture can have the shape or the resolution of a real screen.

Idea to keep: **keys and mouse have one owner at a time, the game or the editor.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Where the game is shown | User (71f): a panel of its own, a tab next to the viewport | As in Unity. A hidden tab is not drawn |
| 2 | What F5 does | User: the Game panel comes to the front and the game has the input. After the stop, the tab from before is back. Option: stay | As in Unity |
| 3 | Key that frees the cursor | User: Shift+F1, can be changed. A click on the picture gives the input back. A short hint when the game takes the cursor | As in Unreal. Escape belongs to the game |
| 4 | Size of the picture | User: Free, 16:9, 16:10, 21:9, 4:3, and 1280 x 720, 1920 x 1080, 2560 x 1440, 3840 x 2160. Bars at the sides | Our field of view is vertical, so a narrow panel cuts off the sides |
| 5 | Extras | User: whole window, camera preview, numbers over the game | |
| A | Who sets the camera of the view | The editor, in its LateUpdate system, after the world transforms. No change in the engine | `DrawScene()` does the same for the window. Works while the game stands still too |
| B | While nothing plays | The panel shows the camera of the scene, if its tab is visible | You see at once what moving the camera does |
| C | Who has the input | One value: the game has it from F5 or from a click on the picture until Shift+F1, another panel, a hold, an error or the stop. After a hold, it has it again if it had it before | |
| D | How the engine knows | `UIManager` gets a switch that replaces what ImGui wants. `InputActions` stays as it is | The click that gives the input is blocked until the button is up (Ch 64), so it does not shoot |
| E | The cursor | `Input` keeps the wish of the game apart from what the editor needs. The editor can overrule the wish, and it comes true again with the input | Today `ViewportPanel` calls `SetCursorCaptured(false)` in each frame, which would erase the wish |
| F | Keys of the editor while the game has the input | Only commands with a new mark: play, first scene, hold, step, stop, free the cursor, whole window. All others wait, also K | K, F and W are keys of games |
| G | Keyboard navigation of ImGui | Off while the game has the input | It is on since Ch 67b, and arrows, Space and Alt would leave the picture. DuckDuckRun uses the arrows |
| H | Text of the game | `UIManager` gets the area of the game. `StartOverlay()` uses its corner, and shows nothing if the panel is hidden | |
| I | Gamepad | Goes to the game while it plays, whichever panel is in front | The editor does not use one |
| J | Helpers | None in the game view, also nothing of what is hidden or locked. `DebugDraw` stays | Lines, icons, grid and hidden entities belong to a view (Ch 71b, 71c) |
| K | Whole window | F11 for the panel in front, Game or Viewport. The panels keep their places. Option: at each start | F11 as in Unreal |
| L | Camera preview | When the main selected entity has a camera, in the lower right corner of the viewport, with the shape of the game view. Option for size and off. Always, also next to the game view: simpler, and it does not come and go | A third `RenderView`, only while it is visible |
| M | Numbers | Own switch in the panel, same lines as the viewport, one function for both | |
| N | Scope | One chapter | The engine changes only in `Input` and `UIManager` |

## Review
- **Wish of the cursor.** A game can ask once in `OnStart()` or in every frame. Both must work after Shift+F1, so the wish must survive. It is erased at the stop.
- **GLFW and a captured cursor.** ImGui gets `NoMouse` (Ch 67b), so no panel is hovered while the cursor is captured. The panel must not lose the input because of that. To try.
- **`IsWindowFocused` and tabs.** A tab that comes to the front gets the focus one frame later. The start must not lose the input in between.
- **A scene of the game that changes the level** forgets the last frame of all views already (`ForgetLastFrames()`).
- **Exceptions in the game.** The state is Broken, so the input goes back to the editor and the cursor is free.
- **Popups of the editor** while the game has the input: a message such as "The first scene cannot be loaded" must get the mouse. A modal popup takes the input away.
- **Old layouts** do not know the panel. `PlaceNewPanel()` puts it next to the viewport (Ch 71c). A saved layout may have it closed, then F5 opens it.
- **Fixed resolution on a small panel.** The picture is scaled down once, without mipmaps, so thin lines can flicker. A limit to name.
- **Cost.** Two visible pictures mean almost twice the GPU time. As tabs, only one is drawn. The shadow map is shared (Ch 67). To measure.
- **Not planned:** `Input::GetMousePosition()` relative to the picture. No game uses it. A note for the first chapter whose game shows a cursor.
- **Rejected:** a game view in the engine (`Engine::SetGameView()`): nothing needs it except the editor. Groups of actions: the input goes as a whole.

## Left out
- Several game views, controls of a phone, a window of its own for the game
- Save a picture (user did not choose it)

## Work
Engine: `Core/Input`, `GUI/UIManager`. Editor: new `Panels/GamePanel.{h,cpp}`, new `Core/GameScreen.h` (shape and place of the picture, without ImGui, for the tests), `EditorApp`, `ViewportPanel` (preview, cursor, numbers), `Commands`, `Core/Layout`, `Core/PlayMode` options, `Icons.h`. Tests for the cursor, the owner of the input, the place of the picture, and which commands run.

Steps: 1. The panel and its camera. 2. Shape and resolution. 3. Who has the input. 4. The cursor. 5. The text of the game. 6. Start, stop, options, numbers. 7. Whole window. 8. Camera preview.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 71g-before | Playing in 71f: text of the game over the inspector | Editor, level 3 |
| 71g-play | Game panel, the duck has hopped, text in the picture | F5, keys |
| 71g-both | Viewport and game side by side | Another layout |
| 71g-shape | 16:9 in a narrow panel, with bars | |
| 71g-free | Shift+F1: input is back, the frame shows it | |
| 71g-whole | Whole window | F11 |
| 71g-preview | Camera selected, small picture in the viewport | |
| 71g-options | Options | |

## To try
- Does ImGui keep the focus of the panel while the cursor is captured?
- Whole window without damage to the places of the docked panels
- `StartOverlay()` with a hidden panel, and below menus and popups
- A test game that captures the cursor, once and in every frame
- GPU time and memory: one view, two views, 4K, preview

## Results
Release build, level 3 of DuckDuckRun, 1600 x 900 window.

- 458 tests pass in Release and Debug. New: `GameScreenTests.cpp`, one line in `ThemeTests.cpp`. Cursor and owner of the input need a window, so they were only tried by hand in a hidden display.
- GPU (RTX 5080, level 3 before the start): viewport 838 x 607 0.45 ms, game panel of the same size 0.42 ms more, preview 251 x 141 0.20 ms more. Game panel alone 1920 x 1080 1.2 ms, 3840 x 2160 5.7 ms and about 420 MB more memory.
- Fault found: a window of the game named "Game" became the panel "Game" for ImGui. Windows of the game now have IDs of their own in the editor.
- Fault found: a shot with a captured cursor is a click next to all panels for ImGui, and took the input away.
- Fault found: the click that gives the input to a floating panel also brought it in front of the text of the game.
- Fault found: a whole-window panel was hidden behind the dock space, until its centre let it through.
- Fault found: a picture of 21:9 could lose one column (251.99998 for 252), because the size was cut and not rounded.
- Limits: windows that a game opens with `StartWindow()` are windows of the editor, not parts of the picture. A click on one takes the input from the game. While the game stands still, its text is gone, because its code does not run.
- Not tried: Windows, a real gamepad, a real display with scale 2 (only in the tests).

## Roadmap
- Row 71g: add whole window and camera preview. Remove its notes when done
- New note: `Input::GetMousePosition()` counts from the corner of the window, for the first game with a cursor
- Ch 72c is not touched. Ch 77 gets its captured cursor

## Open
None.
