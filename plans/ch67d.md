# Ch 67d: Themes and Layouts

Status: grilling (scope decided on 2026-12-28 together with Ch 67c, details checked only in part)

## Goal
The user decides how the editor looks and how its panels are arranged.

## Decisions
| # | Question | Decision | Why |
|---|----------|----------|-----|
| 1 | Appearance | Theme, accent color, font size, scale of the interface, corners, spacing. Roboto Medium | |
| 2 | Themes | JSON files: dark, light, high contrast. About 15 named colors, changes are visible at once | Users can add their own |
| 3 | Own themes | Copy a theme, change it with color pickers, saved as a file. The supplied ones stay unchanged | Pickers and files |
| 4 | Layouts | Several with names, one set for all projects: default, save as, delete, reset | As in Unity and Blender |
| 5 | Colors of the console | Part of the theme | Moved from 67c |
| 6 | Default look | Gray and black with mauve tones, not the blue of ImGui. The theme "dark" is this one | Wish of the user, 2026-12-28 |

Tried in a scratch copy, as a start: black `0E0E10`, panel `18181B`, field `27272B`, line `323237`, text `E4E2E6`, dim text `8E8A94`, mauve `B08FC0`, middle `7A6189`, deep `5E4A6B`, selected row `4A3D54`. A checked box has a background color of its own in ImGui 1.92, which stays blue if it is forgotten. A test should find colors that no name of the theme sets.

Derived: the colors are fields as in 67c. Supplied themes and fonts are in `resources/editor`, which `Paths` finds already, those of the user in `VizPsyche/Editor/themes`. The scale follows the display, times a factor of the user.

## Known from the code
- `LoadIniSettingsFromMemory()` belongs between two frames, but `OnUpdate()` runs after `BeginFrame()`. A hook of ImGui (`ImGuiContextHookType_NewFramePre`, in `imgui_internal.h`) runs at the right moment without a change in the engine.
- `io.ConfigDpiScaleFonts` scales fonts, not spacing. The style has to be built again from its unscaled values when the display changes.
- `FileWatch` (Ch 57) is exported and serves the hot reload.
- Packaging a game (Ch 72b) must leave out `resources/editor`.
- Which panels are open is a preference (67c). A named layout has to store it too.

## Open
A grill of its own before the work: names of the colors, rules for file names, what a layout does with panels of later chapters.
