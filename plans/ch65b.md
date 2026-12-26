# Ch 65b: The Engine Draws

Status: done

## Goal
A program without any code for drawing. The engine draws the active scene through its active camera. The idea to keep: **a scene with a camera is enough for a picture.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Who draws? | The engine, as in Godot. No program calls `Render()` | User |
| 2 | A `Viewport` class now? | No. The engine owns one `SceneRenderer` for the window, `Engine::GetSceneRenderer()` | Nobody needs a second view before Ch 71 |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| 3 | Default shaders | The constructor of `SceneRenderer` loads the lit, the instanced and the outline shader and makes the default `PBRMaterial`. The setters still replace them. Each viewport of Ch 71 needs that too |
| 4 | When is it created? | At the first use. A program with its own renderer pays nothing |
| 5 | No camera | Black window, no drawing. A camera is an active entity with `Transform` and `CameraLens`. The last frame for the reflections is forgotten |
| 6 | Order | After the `LateUpdate` systems, before `OnRender()`. So `OnRender()` can draw on top |
| 7 | What the engine passes on | Size of the window, `ApplyGraphics()` at the start, time, `CPUTimer` |
| 8 | Look of the Sandbox | Color grading table, outline and switches stay settings of the program |
| 9 | Debug lines | If the engine has drawn, it clears them directly after. Lines from `OnRender()` then wait for the next picture, as those from `OnImGuiRender()` do. If it has not drawn, it clears after `OnRender()`, for programs with their own renderer |
| 10 | A default shader does not load | Error in the log and no picture of that kind, no exception. The renderer can be created inside the loop |
| 11 | After a switch | The engine calls `ForgetLastFrame()`, no longer the Sandbox |

## Review
1. **MyGame of Ch 55** has a scene and a renderer of its own. The scene of the runtime has no camera then, so the engine only clears the window, before `OnRender()`. It keeps working.
2. **Who clears the window?** Today only the last pass of the renderer. Without a camera the engine must do it.
3. **Size at the start.** The Sandbox takes 1280 x 720 and gets the real size later by an event. The engine asks for the framebuffer size, and creates it with at least 1 x 1, for a minimized window.
4. **Shutdown.** The renderer goes after the application and before the window.
5. **`OnImGuiRender()` asks for the renderer**, which creates it. Fine for the Sandbox, a program without 3D does not ask.
6. **Later.** The editor must not draw into the window (Ch 67, 71). It needs a switch then, not now.
7. **Changed behaviour:** today, a camera entity without `CameraLens` still gives a picture with default values. From now on the window is black. The panels keep working.
8. **The capture tool stops.** It puts its code into `OnRender()` of the Sandbox. Tested by the reviewer: without that function it ends with an error, also for all later chapters.

## Left out
- Viewports and drawing into a framebuffer: Ch 71

## Work
Engine: `Engine.h/.cpp`, `SceneRenderer.h/.cpp`. Sandbox: remove shaders, material, setup, `OnRender()` and the resize of the renderer. `m_SceneRenderer` becomes a pointer to the one of the engine, so the panels do not change.

`BOOK/build/capture.py`: for a Sandbox without `OnRender()`, put the shot code at the start of its first `LateUpdate` system, with `UpdateWorldTransforms()` after it. That is after all systems and before drawing, as today.

Steps of the chapter:
1. What every program copies today: MyGame next to the Sandbox
2. Default shaders
3. The engine owns the renderer and draws
4. The Sandbox gets shorter
5. MyGame again: a scene, a system, no drawing

Roadmap: new row 65b, notes for Ch 67 and 71 (switch off the drawing into the window). The example in "Rendering Architecture (Chapter 43+)" still calls `Render()`.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 65b-mygame | MyGame without drawing code | Real run of MyGame |
| 65b-no-camera | Black window with the panels: a scene without a camera | `capture.py` |

## To try
- Pictures of the Sandbox before and after are equal in all three paths. A test, not for the chapter
- Length of MyGame, about 30 to 40 lines is the hope

## Results
Done on 2026-12-27.

- Pictures before and after are bit-identical: Forward, Forward+ and Deferred, each plain, without normal maps and with instanced cubes, the comparison, a scene switch, and the MyGame of Ch 55 without any change.
- MyGame: 35 lines instead of 78, plus a scene file.
- Window sizes from 1x1 to 1920x1080 with AddressSanitizer: no errors. Without `defaultlit`, `instanced` or `outline` the program goes on, with an error in the log.
- 157 tests pass, no new warnings with `-Wall -Wextra` in the changed files.
- The Sandbox does not let you delete the active camera, so "Check it" removes its `CameraLens`.

Not tested: Windows, a minimized window, clicking through the panels by hand.

## Open
Nothing.
