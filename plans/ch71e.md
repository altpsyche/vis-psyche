# Ch 71e: Placing

Status: done

## Goal
You put an object where it belongs with one movement: on the ground, on a table, against a wall. You drag copies of it, drop it to the floor with one key, and type the exact distance while you drag.

Idea to keep: **a ray into the scene ends at a triangle. The triangle gives a place and a direction, and the box of the object has to touch it.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | How the surface is found | User: what established engines use. That is a ray on the CPU. Unity's `RaySnap` tests colliders, not meshes. We have no colliders before Ch 75, so our ray tests the triangles of the mesh | Exact place and direction in the same frame, also where the camera sees nothing |
| 2 | How placing starts | User: a switch in the toolbar. While it is on, the square in the middle follows the surface below the mouse. The arrows work as before | Shift and Ctrl stay free for copies and steps |
| 3 | Typed numbers | User: while a handle is dragged. No second way of dragging without the mouse | |
| A | Where the triangles are | `Mesh` keeps positions and indices in a small class `Triangles`, with a function that meets a ray. No OpenGL in it | Tests. Mesh shapes in Ch 75 need the same data |
| B | How the scene is searched | `FindSurface(scene, ray, ignored)` in the editor: first the box of each mesh, from near to far, then the triangles. It stops when the next box is farther away than the best hit | |
| C | What counts as a surface | Every mesh except the dragged entities, everything below them, and hidden ones. Locked ones count | A locked floor is still a floor. A lock is only against clicks (Ch 71c) |
| D | What `Gizmo` knows | `Drag()` receives the surface that was found. It searches nothing | It stays testable without a mesh |
| E | Which part touches | The place of the handles goes to the point, then the object moves along the direction of the surface until its box touches. Same rule for floor, wall and ceiling. Option: the pivot touches instead. Option: a distance to the surface | A wall lamp and a duck need the same rule. A pole has to go into the ground |
| F | Turning to the surface | Option, off at first: the Y axis of the main entity points away from the surface. Several objects turn as one group | Unreal has this as an option too |
| G | Steps on a surface | The two axes along the surface are rounded, the third one is calculated so that the point stays in the plane | Else a step would lift the object off a slope |
| H | Nothing below the mouse | The last good place stays | As with the handles of Ch 71d |
| I | Copy while dragging | Shift when the drag starts, with every handle. The copies move and are selected, the originals stay. Made only after the mouse has moved 4 pixels. Esc removes them and selects the originals again | A click with Shift must not leave a copy that nobody sees. Alt is the camera here |
| J | Dropping | Key End, menu Tool. Each outermost selected object falls by itself. 5 x 5 rays go down over the area of its box, and the highest hit counts | End as in Unreal. One ray from the middle would fall through a gap |
| K | Where a fall starts | In the middle of the height of the box | An object that is sunk up to half comes up again |
| L | Nothing below the object | It stays, and the editor says so | |
| M | Typing | Digits replace the mouse. Backspace to the end gives it back. Tab goes to the next free axis. Calculations (Ch 70) work. Enter or letting go keeps it, Esc goes back. No steps for typed numbers. On a surface, typing means a way along the axes | |
| N | Keys | V switches surfaces, End drops. Both can be changed as every command | Both are free |
| O | Split | None | Seven small steps, less than Ch 71d |

## Review
- **Memory:** measured for all Sandbox models: 901,046 vertices and 1,398,297 triangles are 27.6 MB in main memory, against 68.5 MB of vertices on the graphics card. The game pays this too. A limit until Ch 75 needs it.
- **Time:** 0.76 ms for 100,000 triangles in a loop of its own, on this computer. The largest mesh has 107,390. Dropping onto it needs 25 rays, so about 20 ms, once. A tree of boxes would be faster and is not needed. To measure in the editor.
- **Uneven scale:** the ray goes into the space of the mesh without making its direction 1 long, so the distance stays that of the world. The direction of the surface needs the inverse transposed matrix. Scale 0 has no inverse: such a mesh is left out.
- **Triangles from behind:** they count, and the direction is turned towards the ray. A plane seen from below is a surface.
- **The object below its own mouse:** the dragged branch is left out, or it would climb onto itself.
- **Turning changes the box:** the touching side is calculated after the turn, from the corners of the boxes of its meshes, not from a world box that was made before.
- **Copies and `Gizmo`:** the copies stand where the originals stood, so the drag begins again on them with the mouse place of the press. `Gizmo` needs no new code for it.
- **Copies that are refused** (`CheckCopy`): the drag does not start, and the message says why.
- **Undo:** the picture button is active for the whole drag, so copy and movement are one step (Ch 70e). Dropping is one step. Tests.
- **Ctrl:** still the opposite of steps, also with Shift.
- **Typing and shortcuts:** shortcuts are blocked during a drag already (Ch 71d). Tab and Enter must not reach the navigation of ImGui.
- **End in the hierarchy:** ImGui may use the key to scroll a list. To try.
- **Correction of the roadmap:** it says that 71e needs a depth from the renderer. The ray replaces that. Its note goes, and the note of Ch 75 that `Mesh` keeps no vertices changes.

## Results
- 438 tests with 16,862 assertions pass in Release and Debug. 12 of them are new, in `PlacingTests.cpp`.
- Tried in the hidden display, in the street: floor, road, wall, turning, copy, Shift with a click only, Esc during a copy, undo of a copy, typed numbers with and without a copy, Enter, dropping, nothing below.
- **Found:** the hierarchy takes the keyboard when it shows the new selection, and ImGui then lets go of the handle. So the drag of a copy ended after one frame. Now the hierarchy shows the copy when the drag is over.
- **Found:** "-0.00" next to the mouse. All ways go through `ToText()` now.
- **Time:** a ray over the street took 0.08 to 0.15 ms with the list of objects, dropping one object 0.35 ms. Not measured in the editor: a drop onto a mesh with 107,390 triangles (calculated: about 20 ms).
- **A fall starts in the middle of the box.** An object that overlaps another one in its lower half stands on that one: the box that was lifted into the duck above it stood on the duck and did not fall. A limit for the chapter.
- **Turning on a facade** follows the single triangle, so on a window ledge the object leans. A limit for the chapter.
- When all tools are shown, the square in the middle scales. With surfaces switched on, it places instead.
- **Not tried:** Windows, steps on a surface in the editor (only tests), cobblestones as a mesh.

## Left out
- Corners that snap to corners (key V in Unity)
- Handles without the mouse button, as in Blender
- The shape of the object itself: its box touches, so a ball on a slope has a gap
- Instanced objects as a surface: their places are only on the graphics card (Ch 35)
- Dragging a file from the assets into the picture

## Work
1. `Triangles` in the engine, `Mesh` keeps them, tests
2. `FindSurface()` in the editor
3. Placing with the middle square, switch in the toolbar, key V
4. Touching part, distance, turning to the surface, steps
5. Dropping with End
6. Copies with Shift
7. Typed numbers
8. Tests: ray and triangle, uneven scale, floor, wall, slope, turning, steps, typing, Esc

## Images
Ten, in `build/shots/ch71e.py` of the book: before, surface, upright and turned (a ramp), wall, air and dropped, copy, typed, options.

## To try
- 5 x 5 rays: does an object stand right on cobblestones and at the edge of a sidewalk?
- Starting a fall in the middle of the box: a table over a small object, an object half in the ground
- Time per frame while an object is dragged over the street
- Whether the object jumps when the drag starts, and whether that disturbs

## Open
Nothing.
