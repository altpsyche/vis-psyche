# Ch 67d: Themes and Layouts

Status: done (2026-12-28)

## Goal
The user decides how the editor looks and how its panels are arranged. The one idea to keep: a theme has a few names with a meaning, and the program calculates everything else from them.

## Decisions
| # | Question | Decision | Why |
|---|----------|----------|-----|
| 1 | Appearance | Theme, accent color, font size, scale of the interface, corners, spacing. Roboto Medium | |
| 2 | Themes | JSON files: dark, light, high contrast. Changes are visible at once | Users can add their own |
| 3 | Own themes | Copy a theme, change it with color pickers, saved as a file. The supplied ones stay unchanged | Pickers and files |
| 4 | Layouts | Several with names, one set for all projects: default, save as, delete, reset | As in Unity and Blender |
| 5 | Colors of the console | Part of the theme | Moved from 67c |
| 6 | Default look | Gray and black with mauve tones. The theme "dark" is this one | Wish of the user, 2026-12-28 |
| 7 | Accent | The theme has one. The preference "Own accent color", off at first, replaces it in every theme | |
| 8 | Corners, spacing, borders | Preferences, not in the theme. A theme is only colors | Another theme keeps the density |
| 9 | Changes to a named layout | Stay out of it until the user saves. Choosing it again brings the saved one back | As in Unity |
| 10 | Font of the console | Cousine for the lines of the log, Roboto Medium for its buttons | Times and levels line up |
| 11 | Names of the colors (derived) | 11: Background, Panel, Popup, Field, Button, Line, Text, Dim Text, Accent, Warning, Error | Shades of the accent are calculated, so an own accent works in every theme. 15 were planned, the other 4 were such shades |
| 12 | Shades (derived) | Panel mixed with Accent: 33 % selected row, 45 % checked box, 64 % slider | Gives the approved colors again, to within a few steps |
| 13 | Where (derived) | Supplied themes and fonts in `resources/editor`, own files in `VizPsyche/Editor/themes` and `layouts` | `Paths` finds both |
| 14 | File names (derived) | Letters, digits, space, `-` and `_`, up to 40. No name of a supplied theme, none that differs only in case, none that Windows reserves (CON, NUL ...) | Files can move between systems |
| 15 | A layout file (derived) | JSON with the group "Panels" and the text of ImGui. No window size | One file for both parts |
| 16 | A panel that a layout does not know (derived) | Is closed | Later chapters add panels, and an old layout should look as it was saved |
| 17 | Missing or broken theme (derived) | Missing: dark and a warning, the preference keeps the name. Broken while somebody edits it: the last colors stay | |
| 18 | Scale (derived) | Scale of the display times a factor of the user | |
| 19 | Sandbox and games (derived) | Keep the look of ImGui | The theme is code of the editor |
| 20 | Length (derived) | One chapter, about as long as 67c | |

## Review
Tried in a scratch copy with ImGui 1.92.8:
- All 64 colors are set from the 11 names. A color that is not set shows up in a test that begins with a marker color.
- Loading a layout in the hook `ImGuiContextHookType_NewFramePre` puts the docked panels back exactly, without a change in the engine.
- `ImGui::GetMainViewport()->DpiScale` has the scale of the display (2 on X11 with 192 dpi), 1 on Wayland, where the framebuffer is larger instead. So the editor needs neither GLFW nor `ConfigDpiScaleFonts`. It is right from the second frame. Not tried: a move between two displays, Windows.
- Cousine has only Latin letters (212 characters). Roboto Medium (896, with Greek and Cyrillic) is merged into it for the rest.

Faults found in the plan, and the fix:
- `FieldFile::Load()` renames a broken file. With hot reload, it would take the file away from somebody who is still typing, and could rename a supplied theme in the repository. `FieldFile` gets `Read()`, which only reports the failure. `Load()` uses it.
- An entry that is missing in a file would keep the value of the theme before. Each read starts from the colors of dark.
- A slider for scale, font size or spacing moves away under the mouse while it changes the interface. These values are applied when the slider is let go.
- The yellow of the console cannot be read on light. Each theme has its own Warning and Error. A test checks the contrast: 4.5 for text in all themes, 7 in high contrast.
- The check mark on an own accent may be unreadable: black or white, whichever has more contrast.
- `ScaleAllSizes()` rounds, and twice is wrong. The style is built from new values each time.

Hack: the hook is in `imgui_internal.h`, like `DockBuilder`, which the editor uses already. ImGui calls both unfinished. Named as a limit.

## Results
- 271 tests pass (Linux, Windows build in Wine). Each of the 6 steps builds and passes its tests.
- Tried in the editor: copy and delete a theme, pickers, a file broken and repaired from outside, a missing theme, own accent in dark and high contrast, scale while dragging, 200 % on X11, a window of 420x300, no user folder, layouts saved, chosen, deleted, a layout from before a panel existed.
- `DpiScale` is 0 before the first frame. The style would be empty, and ImGui complains. Now 1.
- A layout without an entry for an open panel: the panel floats, no crash.
- Limit: a layout file whose ImGui text was damaged by hand (a `DockId` without a node) crashes ImGui. Broken JSON is only a warning.
- Limit: theme files have numbers from 0 to 1, not `#B08FC0`. Good exercise.
- Not tried: a move between displays with different scales, MSVC, real Windows.

## Left out
- Following light or dark of the system: GLFW cannot ask for it.
- Renaming a theme or layout: copy and delete.
- Other fonts of the user, icons: icons come when a panel needs them.
- Panels outside of the main window.
- The colors of shapes in the viewport.

## Work
Engine: `FieldFile::Read()`, and `resources/editor/{themes,fonts}` with the license of the fonts.
Editor core, tested: `Theme` (colors as fields, contrast), `NamedFiles` (list, rules for names, delete; used by themes and layouts).
Editor: `Style` (theme and preferences to ImGui), page "Appearance", `Layouts` with its menu under Window, `ConsolePanel` and `PreferencesPanel` without fixed colors.
"Reset Layout" stays and gives the default.

Steps: 1 `Read()`. 2 Theme and the supplied files. 3 Style and fonts. 4 Scale, font size, corners, spacing. 5 Own themes, pickers, hot reload. 6 Layouts.

Tests: every color set, contrast, supplied files complete, rules for names, broken and missing files, a layout saved and loaded.

## Images
| Name | Shows | How it is taken |
|------|-------|-----------------|
| 67d-before / 67d-dark | The look of ImGui, and the theme dark | Editor, same window |
| 67d-light, 67d-contrast | The other two themes | Editor |
| 67d-appearance | The page, with an own accent | Editor |
| 67d-scale | A display with 200 % | X11 with 192 dpi |
| 67d-layouts | Menu and a second layout | Editor |

## Roadmap changes
- 67d becomes Complete, the three notes for it go away.
- 73b: an exported game leaves out `resources/editor`. 68: the installed engine contains it.
- 68b and later: a new panel is added to "Panels" and to the default layout. A new color goes into all three supplied themes.

## To try
- Final values of light and high contrast, by eye and with the contrast test.
- Moving the window between displays with different scales, if possible under Wine or X11.

## Open
Nothing.
