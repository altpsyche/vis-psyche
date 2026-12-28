# Ch 67c: Preferences

Status: done (code, text, images, tools and roadmap written 2026-12-28)

## Goal
The editor gets a window with its options, which are kept for the next start. The reader describes an option in one line, and gets the widget, the entry in the file, the reset button and the search for it. Options in this chapter: camera, viewport, rendering, console, power and keys. Looks and layouts are in Ch 67d.

## Decisions
| # | Question | Decision | Why |
|---|----------|----------|-----|
| 1 | Groups | Appearance, camera, viewport, console, all of them | "I want the editor to have a lot of options to control. I want this great." |
| 2 | Division | Two chapters: 67c Preferences, 67d Themes and Layouts. Scene Documents becomes 67e | Together about 11 steps, 67b had 7 |
| 3 | Description | The fields of Ch 58 (`ComponentField`, `ComponentBuilder`) describe preferences too | One system of description in the engine, as in Unreal and Godot |
| 4 | Keys | Can be changed in the preferences, with a warning for a key that is used twice, and a reset per command | The table of commands from 67b makes it cheap |
| 5 | Camera options | Speed and its steps, sensitivity, inverted mouse, smooth start and stop, field of view, near and far plane | |
| 6 | Camera memory | Place and direction per scene, speed for all scenes. In the user folder, not in the project | A scene opens where the user left it |
| 7 | Viewport options | Render path and quality only for the editor, resolution 50 to 100 %, overlay with single lines that can be switched | |
| 8 | Idle | Without focus, or after some seconds without input. Any input ends it at once | Saves the most power |
| 9 | Console options | Lowest level, times, name of the logger, equal messages in one line, number of lines. All remembered | Colors come with the themes in 67d, or they would have two owners |

Derived, without a question because no option had a real downside:

| # | Question | Decision | Why |
|---|----------|----------|-----|
| 10 | Files | `Editor.preferences.json` and `Editor.cameras.json` in `VizPsyche/Editor`, beside the `Editor.settings.json` of the engine | The settings belong to the engine, the preferences to the editor |
| 11 | When to save | As soon as a widget is released and something differs, and at the end | A crash must not lose options |
| 12 | Window | Can be docked. List of pages on the left, search above it, fields on the right. `Ctrl+,` opens it | As in other editors |
| 13 | Search | Over names and help texts of all pages. The result shows the fields themselves | |
| 14 | Render path and quality | The page changes `GraphicsSettings` of the engine (Ch 55b). No copy in the preferences | They are already separate from those of a game, because of the user folder |
| 15 | Panels | Which panels are open is a preference that no page shows | A closed panel stays closed after a restart |
| 16 | Maximized window | `WindowSettings` gets `Maximized`. The place is not stored | Works for all programs. Wayland does not tell or accept a place |

## Review
Checked against the code on 2026-12-28.

- **The fields fit.** `ComponentBuilder<T>` needs only a `ComponentType&`, not a registry. A test program described a plain struct with it, and added a field for a text outside of any struct (as the keys need) with a function of its own. Both worked.
- **Limits are not enforced.** `FieldRange` is only for the mouse, by its own comment, and `SliderFloat` lets Ctrl and a click type any number. The new file code clamps after reading, and the page after drawing. Components keep their behaviour.
- **`DrawField()` wants a registry**, for fields that point to an entity. A second version without one uses an empty registry.
- **No help texts yet.** `ComponentField` gets `Help`, and the builder `Help()`. The inspector shows it too.
- **Saving must keep unknown entries.** The camera file has a group per scene, but only one scene is open. So saving reads the file, replaces the groups it knows and keeps the others. This also keeps the entries of a newer editor.
- **Two projects can both have `assets/scenes/main.scene`.** The key in the camera file is the full path from `Paths::Resolve()`.
- **Keys and flying.** A command on W alone would run while the camera flies. Shortcuts do not run while the cursor is captured, or while the page waits for a new key.
- **Keys as text.** ImGui turns a key into a name, not the other way round. A small function in the editor goes through all names. Keys that cannot be read keep their default.
- **The lens.** Until now, the camera takes it from the camera of the scene. A switch "Lens of the scene" stays on by default, and the own values count only without it.
- **Smooth stop and idle.** The camera still moves after the last input, so idle begins only when it stands still.
- **Time after waiting.** The time spent waiting must not count, or the first frame after it would move the camera by up to a tenth of a second. The loop sets `prevTime` again, as it does after loading a scene. While idle, the game clock therefore runs slower. In the editor nothing depends on it.
- **Who waits.** (changed while building, see Results) `Engine` gets `SetIdleWait(seconds)`, and `GLFWManager` gets `WaitEvents(seconds)` with `glfwWaitEventsTimeout`. The editor decides when. Games never call it and keep their loop.
- **Frame rate in the overlay** makes no sense while idle. It then says "Idle".
- **Resolution** only changes the size of the view. The panel stretches the picture, and its texture has a linear filter already.

## Left out
- Themes, accent color, fonts, scaling, layouts, colors of the console: 67d
- Preferences per project: a project has no settings of its own before Ch 68b
- Changing the flying keys: they are no commands. A limit in the text
- Line breaks in the console: the clipper needs lines of equal height

## Work
Engine: `Core/ComponentRegistry.h` (`Help`), new `Core/FieldFile.h/.cpp` (load, save, reset, clamp), `GUI/Inspector` (second `DrawField`, help text), `Engine` and `OpenGL/GLFWManager` (waiting, maximized), `Core/Settings`.
Editor: new `Core/Preferences.h/.cpp`, `Panels/PreferencesPanel.h/.cpp`, `Core/IdleTimer.h`. Changes in `EditorCamera`, `LogHistory`, `Commands`, both panels, `EditorApp`.
Tests: fields in a file (limits, wrong types, unknown entries, broken file), reset, smooth camera at different frame rates, equal messages, idle timer. Key names need ImGui, so they are checked by hand or in a test that links it.

Steps:
1. Preferences as fields: `Help`, `FieldFile`, tests
2. The window: pages, search, reset, saving, open panels
3. Camera: options, smooth movement, place per scene
4. Viewport and rendering: resolution, path and quality, overlay
5. Console
6. Keys
7. Power and the window: waiting while idle, maximized

## Images
| Name | Shows | How it is taken |
|------|-------|-----------------|
| 67c-preferences | The window with the camera page | Editor after Step 3 |
| 67c-search | Search over all pages | Editor after Step 5 |
| 67c-resolution-100, -50 | The overlay and the same place with both resolutions | Two captures |
| 67c-console-all, -merged | Equal messages in one line | Before and after |
| 67c-keys | The page for the keys with a warning | Editor after Step 6 |

## To try
- Smoothing time: 0 to 0.3 s, default about 0.1 s. Decided by how flying feels
- Idle: 10 frames per second after 3 s are the starting values. Measure power or GPU load before and after
- Whether the backend of ImGui adds an event in each frame without input, on Wayland and X11. Then the idle timer has to compare values instead
- Whether the window opens maximized at once, without a visible jump

## Results
Built and tested on 2026-12-28. Linux, NVIDIA RTX 5080, release build.

- **Waiting needs a loop.** On Wayland, `glfwWaitEventsTimeout` returned at once, also without input, so the editor kept 60 frames per second although it was idle. The loop in `Engine::Run()` now waits again until the time is over or `OnEvent()` was called.
- **`GLFWManager.h` cannot be included by the editor.** It includes GLFW, which only a system-wide copy provided on Linux. The Windows build failed. The editor now takes the focus from the events of Ch 25.
- Each part owns its options (`EditorCamera::Options`, `ConsolePanel::Options` and so on) and describes them itself. The file only points to them. So there is no `Core/Preferences.h`.
- The rendering page is a copy of the engine settings with fields (`RenderingOptions`), marked `NotSaved()`.
- Smooth movement uses the exact way for each frame: after a second, 30 and 144 frames per second differ by less than 0.1 %.
- Idle: 10 frames per second on Wayland and X11, also at once when another window takes the focus. CPU time of the process in 8 s: 0.12 s instead of 0.65 s.
- A command "Go to the Camera of the Scene" was added, because the camera no longer returns there after a restart.
- Tests: 262 of 262 pass, in debug and release, and on Windows (Clang, Wine). Not tested: MSVC, real Windows, the feel of flying by hand.
- A first start with a tiny window put the preferences window outside. Its first size is now limited to the window.

## Roadmap lines to change
- Row 67c without themes, fonts and layouts. New row 67d Themes and Layouts. Scene Documents becomes 67e
- Notes: the one on display scaling moves to 67d, the three on Scene Documents to 67e, and the mention of 67d in the note on 68c
- Total number of chapters
- Ch 67b, "What's Next": themes, fonts and layouts come one chapter later

## Open
Nothing.
