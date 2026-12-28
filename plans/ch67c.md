# Ch 67c: Preferences

Status: grilling (scope decided on 2026-12-28 together with Ch 67b, details open)

## Goal
The user can make the editor their own: look, size, camera, viewport, console and arrangement of the panels.

## Decisions
| # | Question | Decision | Why |
|---|----------|----------|-----|
| 1 | Groups | Appearance, camera, viewport, console, all of them | "I want the editor to have a lot of options to control. I want this great." |
| 2 | Appearance | Theme, accent color, font size, scale of the interface, corners, spacing. Roboto Medium | |
| 3 | Camera | Speed and its steps, sensitivity, inverted mouse, smooth start and stop, field of view, near and far plane | |
| 4 | Viewport | Render path and quality only for the editor, resolution 50 to 100 %, frame rate limit while nothing happens, overlay | |
| 5 | Console | Levels, search, times, equal messages in one line, colors, number of lines | |
| 6 | Themes | JSON files: dark, light, high contrast. About 15 named colors, changes are visible at once | Users can add their own |
| 7 | Layouts | Several with names, one set for all projects: default, save as, delete, reset | As in Unity and Blender |

Later chapters add the options of their own panels.

## Open
- Where theme and font files are, before the installed engine of Ch 68
- How a preference is described: once, for the panel, the file and the reset button
- Loading a layout or a font has to happen between two frames of ImGui, and an application has no function there
- Keys that can be changed: the table of commands from 67b makes it cheap
- Search in the preferences
- Whether the size and place of a maximized window are kept
