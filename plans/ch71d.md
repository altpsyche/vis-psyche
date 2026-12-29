# Ch 71d: Gizmos

Status: done

## Goal
You take an object with the mouse and move, turn or scale it in the viewport. It works for one object or for many, along the axes of the world or of the object, freely or in steps. Each drag is one step in the history.

Idea to keep: **the mouse is a ray, a handle is a line or a plane. Dragging asks where they meet.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Who draws and calculates the handles | User: all our own, no ImGuizmo | One idea for all three tools, testable. ImGuizmo takes no click while an ImGui item is hovered, and our picture is one. It returns a matrix, which we would have to take apart |
| 2 | Extras | User: snap to surfaces, copy while dragging, toolbar, numbers while dragging | |
| 3 | Split | User: 71d Gizmos (all tools, middle, several objects, steps, toolbar, number next to the mouse). 71e Placing (typed numbers, copy while dragging, surfaces, drop to the floor). Play Mode becomes 71f | Surfaces need a change in the renderer |
| A | Where the mathematics is | `Core/Gizmo`: gets camera, rectangle, mouse and transforms, and returns new ones. No ImGui, no OpenGL | Tests |
| B | How handles are drawn | Into the ImGui draw list, over the picture | Always sharp, also with a resolution of 50 percent, never behind an object, nothing to do for Vulkan |
| C | When a drag is applied | In `ViewportPanel::Update()`, which runs before the picture. The handles are drawn later in the same frame | In `Draw()`, the object would follow one picture later than its handle |
| D | Calculated from | The transforms at the start of the drag, not those of the last frame | No error adds up, and Esc or the right button can go back |
| E | What is written | Moving writes only the position, turning position and rotation, scaling position and scale. Of the outermost selected entities, back into the space of their parent | A value that did not change stays exact, so no difference of a prefab copy appears by rounding (Ch 69c) |
| F | Handles for moving | Three arrows, three squares for planes, one square in the middle for the plane of the screen | As in Unity, Godot |
| G | Handles for turning | Three rings, only the half towards us, and an outer ring around the view direction | As in Unity |
| H | Handles for scaling | Three boxes, one in the middle for all axes. Always the own axes of the object. Never 0 or negative | Along other axes, the object would need shear, which a Transform cannot store (Ch 53) |
| I | Tools and keys | Q only selecting, W move, E turn, R scale, Y all at once. At first: move | As in Unity. While flying, W and E still move the camera, because no command runs then |
| J | Axes | World or own, key X. Own axes are those of the main entity | |
| K | The middle | Common middle (at first), each around its own place, or the main entity. Key C goes through them | The three choices of Blender |
| L | Steps | Options for meters, degrees and factor (0.5 m, 15 degrees, 0.1). A magnet in the toolbar switches them on. Ctrl does the opposite while it is held. Another option: to places that are multiples of the step, instead of steps from the start | |
| M | Toolbar | A row above the picture, not on it. Option to switch it off | On the picture it would cover the overlay (Ch 67c) and handles |
| N | Number next to the mouse | Distance, angle or factor, and the start position as a thin line | Typing comes in 71e |
| O | Look | Options: size in pixels, thickness. Colors for x, y, z in the theme. The one below the mouse is highlighted, others are weak during a drag | |
| P | What has no handle | Entities without a Transform, and hidden ones. Locked ones have one | A lock is only against clicks (Ch 71c) |
| Q | Clicks | A handle comes before the object behind it. A drag that began on one is no click and no rectangle | |

## Review
- **Axis towards us:** with the ray almost along the axis, one pixel becomes many meters. The handle fades below about 10 degrees and cannot be taken. At 10 degrees and 10 m, one pixel is about 0.1 m. During a drag, the last good value stays.
- **Plane at the horizon:** the ray hits it very far away or behind us. Same rule.
- **Ring from the side:** the angle in its plane jumps. Then the way along the line on the screen counts. To try.
- **Turning over 180 degrees:** the angle is added up from frame to frame, or the object turns back.
- **Euler angles:** the same rotation has several sets of three numbers, and `Transform::FromMatrix()` returns only one, so the numbers in the inspector would jump. We take the set closest to the start. Test.
- **Turning below a parent with uneven scale:** calculated with rotations only, without the matrix with scale, so no shear gets into the numbers. The picture can have shear, as in Ch 53. A limit.
- **Parent with scale 0:** no way back into its space. The entity is left out, or NaN gets into the file.
- **Several objects with different rotations, scaling around a common middle:** places move along the axes of the main entity, each object grows along its own. A limit.
- **Undo:** the picture button of Ch 71 is active during a drag, so the history waits already. No new code expected. Test: one drag, one step.
- **The scene is loaded again during a drag** (new build, changed file): the drag ends.
- **The mouse leaves the window:** the button keeps it (Ch 71).
- **`SmoothMotion`:** a value that is not from the last step is shown at once (Ch 63b).
- **ImGuizmo leaves the roadmap:** its row in the table of libraries, the note of Ch 71d, and the decision in the list at the end change.

## Left out
- 71e: typed numbers, copy while dragging, surfaces, dropping to the floor
- Handles for fields, such as the radius of a light
- A cube for the view directions, views from the side without perspective
- Moving a parent while its children stay

## Work
1. `Core/Gizmo`: ray through a pixel, closest point on an axis, point on a plane. Moving one object, with tests
2. Drawing the arrows, taking them in the viewport, Esc
3. Several objects, parents, world and own axes, the middle
4. Turning, and the closest Euler angles
5. Scaling, and all at once
6. Steps, number next to the mouse
7. Toolbar, commands, options, theme
8. Tests: each tool, parents, several objects, steps, angles

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 71d-before | A duck beside its box, and its three numbers in the inspector | Editor of 71c |
| 71d-move | Handles for moving, with toolbar | Editor |
| 71d-drag | During a drag: line from the start and the distance | Editor |
| 71d-rotate, 71d-scale | The other tools | Editor |
| 71d-own | World and own axes at a turned object, two pictures | Editor |
| 71d-several | Lamps turned around their middle, and each around itself | Editor |

## To try
- Size, thickness, from which angle a handle fades
- The ring from the side
- Common middle or main entity at first
- Whether X, C, Y, Q are free in every panel

## Roadmap
71d without ImGuizmo, new row 71e Placing, Play Mode 71f, and all notes that name 71e now.

## Open
Nothing.

## Results
Release and Debug: 426 tests, 16785 assertions, all pass. 19 tests are new (`Tests/src/GizmoTests.cpp`).

Tried in the hidden display with the street scene: moving, turning, scaling, one and three entities, below a turned parent, Ctrl for steps, the magnet, Esc, the right button, undo, options, 50 percent resolution. Each drag was one step in the history, without new code there.

What changed while building it:
- **Toolbar:** it is the menu "Tool" again. A `Command` can have an icon, and `DrawToolbar()` draws all commands of a menu that have one. No second list.
- **Angles:** close to those of the last frame, not of the start. Otherwise the number jumps when an object has turned by half a turn. A test found this.
- **Rounded zeros:** below a turned parent, x became -0.000 when only z should change. Parts of the way below a millionth of it are 0 now. The first try in the editor showed this.
- **Straight up or down:** at a pitch of 90 degrees, yaw and roll turn around the same axis. The roll stays as it was.
- **Click without moving:** changes nothing, also with steps on a grid.
- **Ring from the side:** below about 15 degrees, the way along the line on the screen counts.
- **Middle "Each":** the handles are at the main entity. With own axes, each one turns around its own axis.
- **"All at once":** arrows end outside of the rings, boxes inside. No outer ring. The box in the middle scales. With world axes, the boxes still follow the object, so they can point elsewhere than the arrows.
- **Size in the numbers:** percent, not a factor.
- **Kept as planned:** size 90, thickness 3, common middle at first. Q, W, E, R, Y, X and C were free.
- **Highlight:** the theme color "Pointed". The colors of the numbers in the inspector (Ch 70) are still fixed, and do not follow the new axis colors.

Limits: a parent with a negative scale turns its children in the wrong direction. No threshold: one pixel moves the object.

Not tried: Windows, a scene that is loaded again during a drag, the light theme, an interface with another scale.
