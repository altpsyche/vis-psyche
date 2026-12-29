# Ch 71b: Viewport Helpers

Status: done

## Goal
The viewport shows what has no triangles. Lights, cameras and components of the game have icons that can be clicked, a component can draw its own shape, and a grid shows sizes. None of this can appear in a picture of the game. The idea to keep: **what helps the editor belongs to the view, not to the scene.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Split | User: 71b lines of one view, components that draw themselves, icons, grid. 71c Hiding and Locking, with statistics. Gizmos become 71d, Play Mode 71e | Two subjects, and Chapter 71 alone had 2600 lines |
| 2 | Lines of lights and cameras | User: only for selected ones. An option brings back all | The icon says where a light is. Many ranges cover the picture |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| A | Lines of one view | The functions of `DebugDraw` move into a class `LineList`. `DebugDraw` keeps its functions and passes them on to one shared list, so no caller changes. `RenderView::Lines` is a second list. `Engine` empties all lists after the picture, also those of views without a camera |
| B | Upload | The shared lines and those of all views go into one buffer, once per frame. Each view draws two ranges of it. No buffer changes between two draws, as Vulkan needs it |
| C | Lines of culling | They stay in the shared list, so that a second view can show what the first one sees (Chapter 67) |
| D | Shape of a component | `ComponentBuilder::Shape<&Lane::DrawShape>()`. The function gets the component and a `ShapeInput`: scene, entity, matrix, aspect ratio, renderer, lines. `std::invoke`, so a member and a free function both work. Point light, camera and sun use it too, and the fixed list in `EntityShapes.cpp` goes |
| E | What "selected" means | The whole branch of each selected entity. A click on an oil lamp selects the copy, and the light is a part of it. All selected entities, not only the main one |
| F | Icon of a component | `ComponentBuilder::Icon("...")`: a letter of the icon font. The tree uses it too, where all components of games had the same puzzle piece |
| G | Who gets an icon in the viewport | Camera, sun, point light, sky, and components of the game with an icon. One per entity. Only with a `Transform`: the moon and the sky of DuckDuckRun have no place, so they stay in the tree only. No icon for what is switched off |
| H | How icons are drawn | `IconPass` in the engine: squares that face the camera, with a constant size in pixels, from `RenderView::Icons`. The editor supplies the list and the image. Not with ImGui on top, because that knows no depth and no picture of numbers |
| I | The image | A distance field from the icon font, made by `imstb_truetype.h`, which comes with ImGui. Sharp at each size, and the dark edge around the icon comes from the same value |
| J | Clicks | The icons are drawn into the picture of numbers too. Click, rectangle, list, highlight and outline work without a change in `ViewportPanel` |
| K | Behind objects | Weaker, with an option for the strength, as with the outline and the lines. A click there hits the wall. The list finds the icon |
| L | Icon inside of its lamp | An icon counts as a ball around its place, so its front is closer to the camera. Otherwise the lamp would always hide the icon of its own light |
| M | Close to the camera | An icon fades away below about 1 m and cannot be clicked. The camera of the editor starts exactly where the one of the scene is |
| N | Grid | `GridPass`: one pass over the whole picture that calculates where each pixel looks at the ground. Lines of 1 m and 10 m, larger steps when the camera is far away, no end. X red, Z blue. Weaker in the distance, invisible behind objects |
| O | Grid and floors | A floor often is at height 0 too. The grid moves a bit towards the eye, as the lines do (Chapter 61) |
| P | Order | Grid, outline, lines, icons (changed while building: a grid on top of the outline would cross it). After the tone mapping, so colors arrive as they are |
| Q | Commands | "Grid" with G, "Icons" without a key. Ctrl+L stays for the lines of all lights and cameras. That option gets a new name in the file, because the saved "on" would win over the new default |
| R | Options | Icons: on, size, strength behind objects, and one switch each for lights, cameras, sun and sky, components of the game. Grid: on, step, lines per large step, height, strength, distance. New theme color `Grid` in all three themes |
| S | Example in the game | `Lane` of DuckDuckRun: its cars exist only while the game runs, so the editor shows nothing today. It draws its length, an arrow with the direction, and the smallest and largest gap. It gets an icon. `Car` draws the box that hits the duck |

## Review
- **The lamp hides its own light.** Checked in `oil_lamp.prefab`: the light is in the middle of the lamp, and the picture of numbers draws the glass like a wall. Without decision L, no lamp icon could be clicked. The size of the ball needs an experiment.
- **A selected copy would show nothing.** `DrawEntityShapes()` compares only with the main entity, and the light is a child of it. That fault exists already, and icons would make it obvious. Decision E.
- **Icons do not need a place in the tree of kinds.** `GetKind()` says "Prefab" for a copy whose root is a light. The viewport asks for the components instead.
- **Lists that nobody draws would grow.** `SceneRenderer` visits only views with a camera, and a closed viewport has none. So `Engine` empties them.
- **50 % resolution.** The size of an icon is in pixels of the picture. The editor multiplies it by the resolution and the scale of the screen.
- **A letter that the font does not have** gets the icon for "Component", not an empty square.
- **A shape is code of the game that runs in the editor.** A null pointer in it closes the editor. That already holds for the constructor of a component. Pitfall in the text; an exception is caught by nobody before 71e.
- **Later chapters.** 71c needs a list of hidden entities in the view, next to these lists. 71d can draw its handle with `RenderView::Lines`. 71e gives its game view none of them, so it needs no switch: that line in the roadmap goes. 75 and 80 use `Shape`.
- **No new direct OpenGL calls** outside of `OpenGL/`: both passes use `Renderer`, `Texture` and `ShaderStorageBuffer`.

## Left out
- Hiding, locking, statistics: 71c.
- Icons in the Sandbox: it has no icon font, and its object list is enough. It gets the grid as a check box.
- Walls of the grid (XY, YZ): they make sense in views from the side, which do not exist.
- Icon images from files. A letter needs no file, no import and no theme.
- Snapping to the grid: 71d.

## Work
Engine:
1. `LineList` from `DebugDraw`; `RenderView::Lines`; ranges in `DebugLinePass`; `Engine` empties the lists
2. `Shape` and `Icon` in `ComponentRegistry`; `EntityShapes` uses them
3. `IconPass`, `icon.shader`, `icon_id.shader`; `SelectionPass` draws the icons too
4. `GridPass`, `grid.shader`

Editor:
5. `Core/IconImage`: distance fields of letters. Tests
6. `Core/ViewportIcons`: which entity has which icon and color. Tests
7. `ViewportPanel`, `EditorApp`, themes, options, commands; the tree uses `Icon`

Game: `Lane` and `Car` in DuckDuckRun, a commit of its own.

Then the chapter in the same order: lines, shapes, icons, clicks on them, grid.

## Roadmap lines to change
Row 71b, new row 71c Hiding and Locking, 71c to 71d, 71d to 71e, all notes and rows that name them, the total, and a decision line in `plans/roadmap.md`.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 71b-before | Level 3: no sign of lanes and lights | Editor of 71 |
| 71b-after | The same with icons and grid | Editor |
| 71b-lane | A selected lane with length, direction and gaps | Editor |
| 71b-light | A selected oil lamp with the range of its light | Editor |
| 71b-wall | Icons behind a house, weaker | Editor, street |
| 71b-field | The distance field, as a texture | RenderDoc |
| 71b-grid | Grid from far away, with two steps | Editor |
| 71b-views | Second view without the lines of the first | Sandbox |

## To try
- Size of the ball of an icon (L): its radius on the screen, with a smallest value of about 0.3 m. The oil lamp and the street lamps decide.
- Grid on the floor of the street and of level 3: strength, and whether it flickers from far away.
- Size of the letters in the image: 48 pixels with an edge of 8. Checked at icon sizes from 12 to 96.
- Cost of grid and icons, in the street and with ten streets.

## Open
Nothing.

## Results
Engine, editor, tests and the change in DuckDuckRun are done. 401 test cases pass in Release and Debug, and the test of the installed engine too.

Settled by trying:
- The ball of an icon has at least 0.3 m. Street lamps and the oil lamp do not hide the icon of their own light, also with "Behind Objects" at 0.
- Grid: color 0.75, opacity 0.6, thin lines half as strong. With 0.6 and 0.4, nobody could see them on the cobbles.
- Letters of 48 pixels in squares of 64. Sharp at 32 and 64 pixels.
- "Lights and Cameras" is now "All Shapes" (Ctrl+L), because components of the game are in it.

Measured on the development machine, viewport 838 x 631:

| What | Street, 12 icons | The same with 1000 more lights |
|---|---|---|
| Making the list of icons, CPU | 0.015 ms | 0.054 ms |
| Drawing them, GPU | below 0.01 ms | below 0.01 ms |
| A click, CPU | 0.4 to 0.9 ms | 1.8 to 2.2 ms |
| Grid, GPU | below 0.02 ms | below 0.02 ms |

Tried: click on a lamp (copy, then its light), rectangle over lanes, list, icons behind a house, Ctrl+L, G, 50 % resolution, size 64, strength 0. In the Sandbox: all three paths, a second view without helpers, window of 1 x 1 pixels and back. No OpenGL errors in a debug context.

Found while building (for the pitfalls):
- An entity with a light and a component of the game had a bulb in the tree and a road in the viewport. Both now ask `FindGameIcon()`.
- `imstb_truetype.h` and `imgui_internal.h` cannot be in the same file: both declare `stbrp_node`.

Not tried: Windows.
