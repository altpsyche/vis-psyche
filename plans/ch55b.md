# Ch 55b: Settings and Quality Levels

Status: done

Follows `plans/ch55.md`, which has the paths and the user folder.

## Goal

The reader chooses a quality level, closes the program and finds the choice again. A damaged settings file never stops the program. The one idea to keep: a file that people can edit is input, so check every value.

## Decisions

Made by the user:

| # | Question | Decision | Why |
|---|---|---|---|
| 1 | What do the settings keep? | Window, VSync, debug context, render path, and a quality level Low, Medium, High or Custom for SSAO, SSR, bloom and shadow map size | A game menu can use it as it is (Ch 79). Scene values wait for Ch 59 |
| 2 | Are the existing sliders saved? | No. Only a new section "Quality" is saved. The old sliders stay experiments | Pictures of later chapters match the reader's window |
| 3 | Where is the file? | In the user folder (Ch 55) | |
| 4 | Where is the saved render path chosen? | The control moves to "Quality". The section "Render Path" keeps the comparison and is called "Comparison" | One control, one truth. Only "Quality" is saved |

Decided without a question:

| Topic | Decision |
|---|---|
| Name of the file | `Sandbox.settings.json`, after the program like the log, so the editor (Ch 81) has its own window size |
| Debug context | Optional: if the entry is missing, the build type decides as before. Saved only if it was in the file |
| Owner | `Engine` owns the `Settings`: `GetSettings()` to read, `GetGraphicsSettings()` to change. The Sandbox calls `ApplyGraphics()` with them |
| Data | `Settings` with `WindowSettings` and `GraphicsSettings`, plain structs. Functions to read, write and get a level. JSON only in the `.cpp` file, with `ordered_json`, so the file keeps the order of the struct |
| Levels | Medium is the picture of today: SSAO 16 samples, SSR 64 steps, bloom, shadow map 2048. It is the default, so all pictures of the book stay valid. Values of Low and High come from the measurement |
| Level and values | With Low, Medium or High the file's single values are ignored, so better levels in a later version reach everybody. They count only with Custom. Changing a value in the section makes the level Custom |
| Render path | Saved, but not part of a level: it changes the cost, and almost nothing in the picture (Ch 50) |
| When it is applied | At the start and when the section changes, not every frame. Otherwise the old sliders would do nothing |
| Order at the start | `CreateApplication()` sets defaults in `EngineConfig`, then the file replaces them, then the window is created. The engine keeps a copy of the defaults for Reset |
| API | `SceneRenderer::ApplyGraphics(const GraphicsSettings&)`, `ShadowPass::SetResolution()`, `Engine::SetVSync()`, `GLFWManager::GetWindowSize()` and `GetFramebufferSize()` |
| Broken file | Not JSON, or something other than an object at the top: warning, defaults, and the file is renamed to `settings.broken.json` instead of overwritten. Wrong type or a value outside its limits: warning, the default or the limit |
| Saving | In `Engine::Run()`, after `OnDestroy()` and before `Shutdown()`, which destroys the window. Only after a normal end. First into a second file, which is then renamed, so a crash cannot leave half a file |
| Reset | Button in the section |

## Review

| Finding | Consequence |
|---|---|
| Tested with json 3.10.4: text instead of a number throws, a list instead of an object throws. -5 as `unsigned` becomes 4294967291 and a large number becomes a wrong `int`, both without an error | One small function: `is_number_integer()`, read as `double`, then the limits, then `int`. `is_number()` is not enough, 1280.7 would become 1280. As `int64_t`, 18446744073709551615 becomes -1 |
| `1e400` in the file throws `out_of_range`, not `parse_error` | `parse()` with exceptions off: tested, the result is then "discarded" like any broken file |
| Debug and release builds share the file. A saved debug context would switch it on in release builds and spoil the times, or switch it off in debug builds and hide errors | The entry is optional |
| After the first run, the file wins over `config.Width` in the code | Pitfall, and Reset goes back to the code |
| `capture.py` changes `config.Width` and `m_WindowWidth` in the code and fails if the picture has another size | Works only with an empty user folder. Its pattern must match the new `OnCreate()` |
| `m_WindowWidth` and `m_WindowHeight` of the Sandbox are fixed to 1280x720, and the first `SceneRenderer` gets that size. With a saved size there may be no resize event | The Sandbox asks the window for its size in `OnCreate()` |
| The resize event has the size of the framebuffer. On a scaled display it is larger than the window, so saving it would make the window grow with every start | Save the size of the window. Remember the last size that was neither minimized nor maximized. Expected from GLFW, not tried |
| The shadow shader reads the size with `textureSize()` | Another size needs no shader change |
| The bias of the shadow is fixed (0.001 to 0.005), but a texel at 1024 is twice as large | Look for stripes at Low. If they show, Low keeps 2048 |
| After a new shadow map, debug views show the old texture for a frame | Create it at the start of a frame, not between passes |
| SSAO, SSR and bloom are now in two places of the panel. After an old slider the level still says Medium | The section shows "changed in another panel" when the values of the renderer differ. A cost of decision 2 |

Not clean, and named in the chapter:

- A crash loses the changes since the start.
- Changes made in an editor while the program runs are overwritten at the end.
- Unknown entries in the file are lost when it is saved.

Review by the Fable model on 2026-12-25: pass after fixes. The fixes are in the tables above.

## Left out

- Saving scene values, camera and materials (Ch 59)
- Full screen, choice of the monitor, a game menu (Ch 79)
- Choosing a level by looking at the GPU
- Reading the file again while the program runs

## Work

Engine: `Core/Settings.h`, `Core/Settings.cpp` (new), `Engine`, `EntryPoint.h`, `GLFWManager`, `SceneRenderer`, `ShadowPass`, `VizEngine.h`, `VizEngine/CMakeLists.txt`, `SandboxApp`, `Tests/src/SettingsTests.cpp` (new).

| Step | Builds afterwards |
|---|---|
| 1. Settings to JSON and back, with tests | Everything, not used yet |
| 2. Window and debug context from the file | The size of the window survives |
| 3. Broken and strange values | Everything |
| 4. Quality levels, shadow map size at runtime | Everything |
| 5. The section "Quality" | Everything |

Tools: `capture.py` and `shots/common.py` (size of the window, empty user folder for each picture).

Other text: `ROADMAP.md` (new row 55b), `INDEX.md`, `CLAUDE.md`, `A_Reference.md`, `A-panels.png` because of the new section.

## Images

| Name | Shows | How it is taken |
|---|---|---|
| 55b-low, 55b-medium, 55b-high | Same view, three levels | `capture.py`, view with gold sphere, shadow and contact shadows |
| 55b-times | GPU times of two levels | Overlay |
| 55b-quality | The section with Custom | `capture.py` |
| 55b-broken | Warnings for a damaged file | `terminal.py` |

## To try

| Experiment | Decides |
|---|---|
| GPU times and pictures for SSAO 8, 16, 32, SSR 32, 64, 128 and shadow map 1024, 2048, 4096 | Values of Low and High. A level must be clearly cheaper or visibly better |
| Stripes in the shadow at 1024 | Whether Low may use it |
| Pictures at Medium against Ch 55 | Must be equal |
| Change of the shadow map size while the comparison runs | No OpenGL error |

## Results

Engine code, tested on Linux (RTX 5080, X11 and Wayland) on 2026-12-25.

GPU times in ms at 3840x2160, Forward+, debug build, no VSync:

| | Shadow | SSAO | SSR | Total |
|---|---|---|---|---|
| Low: SSAO 8, no SSR, shadow map 1024 | 0.011 | 0.67 | 0 | 1.65 |
| Medium: SSAO 16, SSR 64, shadow map 2048 | 0.020 | 1.16 | 2.16 | 4.33 |
| High: SSAO 16, SSR 128, shadow map 4096 | 0.045 | 1.17 | 3.68 | 5.89 |
| Medium with SSAO 32 | 0.024 | 2.19 | 2.16 | 5.36 |
| Medium with SSR 32 | 0.020 | 1.18 | 1.36 | 3.54 |
| Medium without bloom (0.27) | 0.022 | 1.18 | 2.20 | 4.12 |

Surprises:

- SSAO with 8, 16, 32 or 64 samples never differs by more than 5 of 255, because of the blur. So High keeps 16. At 32 it would cost 1 ms for nothing.
- SSR: more steps change few pixels (0.03 to 0.1 %), but those strongly, up to 80 of 255. Without SSR about 2 % of the pixels change clearly.
- The size of the shadow map costs almost no time here. It costs memory: 4, 16 and 64 MB. No stripes at 1024, only softer edges.

Different from the plan:

- No `GetWindowSize()` and `GetFramebufferSize()`. The engine sends one `WindowResizeEvent` after `OnCreate()`, so every program gets the real size, also `MyGame` from Ch 55, without a change.
- `SceneRenderer::UsesGraphics()` compares the values for the line "Another section has changed the picture".
- `ShadowPass::SetResolution()` only keeps the number. `Process()` makes the new map, so nobody sees an empty one.
- `UIManager::SliderInt()` uses `ImGuiSliderFlags_AlwaysClamp`: Ctrl and a click would allow values outside the limits, which then land in the file.
- Windows smaller than 200 pixels are not remembered.
- `EngineConfig::Graphics`: the application can have defaults of its own.

Checked: 13 pictures (three paths, SSAO and SSR on and off, instanced cubes with outline) equal Ch 55 in every pixel. Stress run with changing sizes, paths, comparison and shadow maps: no OpenGL error. Size of the window after resize, maximize, minimize, 120x90, exception and Reset. Broken file, wrong values, read-only folder. GCC debug and Clang release build, no new warnings. Tests: 20 cases.

Not checked: Windows, a scaled display (the virtual one ignored the scale), a click on each control of the section.

## Open

Nothing.
