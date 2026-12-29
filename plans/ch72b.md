# Ch 72b: Previews

Status: done

## Goal
The asset browser shows a picture of each model, prefab and material instead of an icon. The renderer learns to draw several scenes in one frame, and a small studio with its own light is the second one. You can turn an object in its tile and see it from another side.

Idea to keep: **what belongs to one scene is kept with that scene, not in the renderer.** Chapter 67 did the same for one picture.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | When are pictures made? | User: only files that are visible in the browser, one at a time, in quiet moments. The rest of the loading cost waits for Ch 79 | Drawing takes under 2 ms, loading up to 497 ms on the main thread |
| 2 | Extras | User: pictures of scenes, turning the object, a large picture at the mouse. Not: pictures in fields and lists | |
| 3 | Scope | User: two chapters. 72b Previews (this one), 72c Thumbnails (thread, disk, textures, skies, scenes, large picture). Later ones move: 72d Changing Files, 72e Materials and New Assets, 72f Creating and Opening Projects | About twice a normal chapter |
| A | How a second scene is drawn | One renderer, several scenes. What the renderer keeps for one scene moves into a struct of its own: lights and their buffer, shadow map, computed sky, lists and counts, warnings, GPU times | Unreal (`FScene`), Godot (scenario), and what Vulkan needs: a buffer must not change between two scenes of one frame. A second `SceneRenderer` would load all shaders again |
| B | Who owns it | The engine, as with views: `Engine::AddScene(name)` and `RemoveScene()`. `AddView()` takes the scene, and without one it shows the active scene | One rule for both |
| C | Order in a frame | Other scenes first, the active one last, so that the window still ends the frame | Ch 67 needs the window at the end |
| D | `GetLightManager()`, `GetObjectCount()` and others | Still answer for the active scene | Statistics, helpers and Sandbox use them |
| E | Lines of `DebugDraw` | Only in views of the active scene | They would cross every picture |
| F | Background | `RenderView` can name a color that replaces the sky. The sky still gives light | Metal is black without a sky, but a photo behind the object disturbs. Tested, see below |
| G | Light of the studio | One sun with a shadow, and a sky that the editor calculates: grey with bright areas like lamps in a studio. No file | No license, and the same in every project |
| H | Size | The object is scaled so that it always has the same size, and stands in the middle | The shadow map covers 15 m around the origin (Ch 35). A house would have no shadow, a bottle a few blocks |
| I | Camera | 30 degrees, from the front right and above. As close as possible with all corners of the box in the picture | A sphere around the object leaves half of the tile empty, see the test |
| J | What the studio removes | Lights, skies and cameras of a prefab. No behaviour starts | A prefab with a sun would change its own picture. Emissive materials still glow |
| K | Material | On a sphere | Unity, Unreal, Godot |
| L | Parts of a model | Meshes and materials get pictures too. Textures in 72c | They are loaded as soon as the model is open |
| M | Quiet moment | No input for 0.3 s, no button down, no game that plays, no drag. While pictures are missing, the editor does not slow down | |
| N | Memory | When no picture is waiting, `Assets::RemoveUnused()` frees what was loaded only for pictures. Not while a material has unsaved values, because it would forget them | 64 files raised the memory from 200 to 438 MB |
| O | Kept pictures | 256 x 256, in memory, with mipmaps. The 300 that were seen last stay | 0.35 MB each |
| P | A changed file | Gets a new picture. Also a material with unsaved values, when its slider is let go | |
| Q | Turning | "Turn the Picture" in the menu of a tile. Then a drag in this tile turns the object, live. Escape or a click elsewhere ends it. "Reset the Picture" goes back. The angle is kept for each project in the folder of the user | User asked for it. As in Unreal, a mode, because a drag normally carries the file |
| R | Failure | The icon stays, darker. No second try until the file changes | The console has the reason |
| S | Options | Pictures on or off, background color | Off: the icons of Ch 72 |

## Measured before the plan (Sandbox, Release)
- 64 models, prefabs and materials: 2.1 s of loading, 42 ms of drawing. Largest: FlightHelmet 497 ms, then 156, 120, 119. DuckDuckRun: 15 files, 275 ms.
- One picture of 256 x 256 takes 0.3 to 1.6 ms, the first one 9 to 12 ms.
- Only a sun, without a sky: gold is almost black. With a sky: gold is gold.

## Review
- **A prefab can contain components of the game.** The library is unloaded after a new build (Ch 66e), and a scene that still has a list for such a component would crash. `GameLibrary::Close()` calls the engine before that, and there each additional scene is emptied with `Renew()`. The studio must accept that its scene is suddenly empty.
- **The computed sky** has tables for one sun. Two scenes that share it would calculate it again in each frame. It moves into the struct, and is made only when a scene has an Atmosphere.
- **The warnings** "2 environments are active" remember a count. With one count for two scenes, they would come in each frame.
- **The GPU timer** expects one end per frame, so each scene has its own.
- **The shadow map** and its last result move out of `ShadowPass`, as the textures of the other passes did in Ch 67. `EntityShapes` and the Sandbox ask the renderer instead.
- **The buffers of lines and icons** are written once per scene. Allowed in OpenGL. The studio has neither, so it writes nothing.
- **The picture of a view is written again** for the next file, so each tile gets a copy (`Texture::Copy()`, in the OpenGL folder).
- **Reflections of the last frame** would show the file before: `ForgetLastFrame()` for each new object.
- **Quality settings of the user** also count for the studio. A picture made with "Low" stays poorer until it is made again. Named as a limit.
- **Loading still stops the editor** if you begin to move at the wrong moment. Named as a limit, Ch 79 solves it.
- **Undo after freeing**: a deleted object comes back from its text (Ch 70e) and loads its files again. To be tested.
- **Rejected**: a `SceneRenderer` for each scene (all shaders twice, settings twice). A small renderer only for previews (the picture would not look like the object in the scene).

## Left out
- Textures, skies, scenes, the folder on the disk, the large picture (72c)
- Pictures in fields and lists (user)
- The editor for materials, which uses the studio (72e)

## Work
Engine: new struct for what belongs to one scene, `SceneRenderer`, `ShadowPass`, `EntityShapes`, `DebugLinePass`, `RenderView` (background color, scene), `Engine` (`AddScene()`), `Texture::Copy()`. Editor: new `Core/Studio` (content, size, light, camera), new `Core/Previews` (what waits, what is ready, quiet moments), `AssetPanel`, `BrowserPlaces` or a file next to it for the angles, `EditorApp`. Sandbox: `GetShadowPass()` call. Tests: camera fits all corners, size, what the studio removes, order of waiting, which picture is dropped, angles in the file.

Steps: 1. What belongs to one scene. 2. The engine draws several scenes. 3. The studio. 4. Pictures in the browser. 5. Quiet moments and memory. 6. Turning.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 72b-browser | Folder with prefabs: icons before, pictures after | Editor, same folder, option off and on |
| 72b-materials | Materials as spheres | Editor |
| 72b-sky | Gold without and with the light of the studio | Editor, sky of the studio off in a copy of the code |
| 72b-size | House and bottle with and without the scaling, shadows | The same |
| 72b-turn | A tile before and after turning | Editor |

## To try
- Brightness of sun and sky: a white and a black material must both have a visible shape. Decide with all 64 files side by side.
- Size of the object against the 15 m of the shadow map: smooth shadow edge on the FlightHelmet.
- Costs: frame time while pictures are made, editor with 10,000 files, memory after all 64.
- All three render paths. Rebuild of DuckDuckRun while pictures of its prefabs are made.

## Open
Nothing.

## Results (engine and editor code, 2026-12-29)
- 474 test cases pass in Release, in Debug and with clang-cl in Wine. No new warnings with `-Wall -Wextra`. The Debug build logs no OpenGL errors, only two performance notes about shaders.
- Same pictures in Forward, Forward+ and Deferred. The Sandbox draws as before.
- Seen working: unsaved values of a material and their undo, a changed file, a broken file (grey icon, picture again after the repair), parts of a model, the options, turning, reset. During play nothing is loaded, and the pictures follow after Stop.
- The game library was loaded again while pictures were made, and while a picture was turned. No fault, and the new angle is kept.
- Graphics memory with all 35 models of the Sandbox: 735 MB before, about 1300 MB at the peak, 800 MB when done.
- Project with 36,000 files: starts and shows its folders. Its frame time was not measured.
- Three of the sample models use compressed or packed data that our loader cannot read. They keep a grey icon.
- Surprise: the left wall of `house_brick.prefab` has exactly the grey of the background. The fit is right, but the house looks cut off. The background is an option. Name it in the limits.
- Surprise: a prefab with small things far apart (`chess_pieces.prefab`) gives an almost empty picture.
- Old fault from Chapter 72: the file menu of the asset browser closed on the first press, because it was opened inside the child window of the items. It is drawn after `EndChild()` now. Chapter 72 needs the same correction.
- Decision N was missing in the first version: `RemoveUnused()` also threw away unsaved values of a material without a user. It now waits until nothing is unsaved, and runs only in quiet moments. Seen: change a color, delete the object, undo, and the color is still there.
- Not tested: the editor window on Windows.
