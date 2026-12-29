# Ch 70d: Lists and Prefab References

Status: done

## Goal
A component of a game can have a list of values, and fields that point to a prefab or to a scene. The reader gives DuckDuckRun a third level: lanes with random traffic, made in the editor. The idea to keep: **a list is one field with many values. Whatever works for one value has to work for each element.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Who uses it in DuckDuckRun | User: a new level 3 with lanes. Levels 1 and 2 stay as they are | Their difficulty is tested, and their cars stay visible in the editor, which cannot play before 71c |
| 2 | What an element can be | User: any single value that a field can have, but no true/false. No groups of values | A group is an entity, as with a lane. Groups would need descriptions inside of descriptions |
| 3 | What a change of an element is in a copy | User: a change of the whole list, with one mark | An element is known only by its number. An insertion in the file would move the change to another element |
| 4 | Fields for scenes | User: yes, in this chapter. `Level::Next` uses it | Typing errors are seen in the editor, and the export (73b) can follow the field |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| A | Type of a list | `std::vector<T>` in the component. `FieldValue` gets a pointer to a vector for each type of element, and each visitor one template that calls itself for the elements. The compiler still finds a missing type |
| B | True/false | `std::vector<bool>` stores bits, so there is no pointer to an element. `Field()` says so with a `static_assert` |
| C | Type of a prefab field | `std::shared_ptr<const Prefab>`, like meshes, materials, skies and textures. The field keeps the prefab loaded. `AddPrefab()` also takes this pointer |
| D | Type of a scene field | `SceneLink { std::string Path; }`, like `MessageName`. A scene cannot be kept loaded. The files stay as they are, because it is written as a text |
| E | In files | A JSON list. The whole list replaces the one of the component. An element that cannot be read keeps its place and is empty, and the log says so |
| F | Numbers of elements in the inspector | From 1 on. "Cars 1", "Cars 2" |
| G | Editing a list | A line with the count that folds, Add, a handle for dragging to another place, and a menu for each element: Duplicate, Insert, Remove. Clear and Reset for the list. An option for how many elements are shown before a list starts folded |
| H | Several entities | Lists of the same length are edited element by element, as other fields. With different lengths there is a dash, and a button that gives all of them the list of the main entity |
| I | Dropping | A copy of a prefab from the hierarchy can be dropped on a prefab field, which takes its file. Dropped on a list, it is added |
| J | Missing files | The field keeps the path and shows "missing". It can be saved. Use Another File (69d) also changes the fields |
| K | Old inspector of the Sandbox | Lists as lines with Add and Remove |

## Review
Faults found, checked against the code:
- **Ten places look into fields by their type**: Duplicate, the replacement of materials, shared materials in a scene file, rounded angles, kept references (69d), the comparison of a copy with its file, `CheckApply()`, the count of lost references before deleting, and the limits of options. All of them would silently skip the elements of a list. They get one function that visits each value of a field.
- **An entity that is null has no entry in a file.** In a list, that would move all later elements up. It has to be written as `null`.
- **Kept references have the name of the field** ("Door.Lock"). For a list, the number belongs to the name ("Door.Locks.2"). Moving or removing elements has to move these names too, or the reference comes back in another place.
- **A material without a file is a number in the scene file.** `IsMaterial` (69d) renumbers it for missing prefabs. It has to look into lists too. But the editor uses the same flag to show the values of a material (70c), and `std::get()` would throw an exception for a list. A list of materials gets no such section, only its elements.
- **A pointer to a prefab is old after the file has changed**, because each version is a new object. `AddPrefab()` takes the newest one by its path, and two fields are the same if their paths are the same.
- **A path alone would not be enough for prefabs**: after a scene switch, `Assets::RemoveUnused()` frees what nobody holds, so the first car would read its file in the middle of the game.
- **A prefab whose component points to the prefab itself** is allowed, such as an enemy that creates another one. The check for circles (60b) looks only at copies inside. While the file is read, the field gets a placeholder that is used only for the comparison.
- **Cars that a lane creates would be saved** when the game is built again while it runs (66e), and the lane would create them a second time. They get `Transient`.
- **`NumberChange` remembers a field**, and an element can go while the mouse holds it. It has to check the length of the list.

## Left out
- Lists of groups. An entity for each group does the same today. A chapter for them only if a game needs it.
- `vec2`: still without a user.
- Cars of a lane in the viewport of the editor: a component can draw itself from 71 on, and plays from 71c on.
- Dragging files into a field: 72.

## Work
Engine:
1. `FieldValue` with lists, a prefab and a scene; `Field()` for lists; a function that visits each value
2. Writer and reader, with `null` for empty elements
3. `AddPrefab()` with a pointer, `FindID()` for prefabs, `SceneLink`
4. The ten places, and kept references with a number
5. The old inspector

Editor:
6. `FieldPlace` with the number of an element; several entities; changes of the list
7. Widgets for prefabs, scenes and lists
8. Tests for 1 to 4 and 6

DuckDuckRun:
9. `Lane` with speed, gap and cars, and `Level::Next` as a `SceneLink`
10. Level 3, made in the editor from a copy of level 2. The file is also a download

Roadmap: row 70d with scenes, the notes for 70d go, the note of 73b names scene fields, a note for 71c about the lanes. The chapters 70c and 66f stay as they are.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 70d-lane | Level 3 in the editor with a lane selected, and its list of cars | Editor in the hidden display |
| 70d-list | An element while it is dragged to another place | the same, cropped |
| 70d-prefab | The list of prefabs with a search | the same, cropped |
| 70d-mixed | Two lanes with lists of different lengths | the same, cropped |
| 70d-copy | A changed list in a copy, with its mark and both contents | the same, cropped |
| 70d-game | Level 3 in the player, with both kinds of cars in one lane | Player in the hidden display |

## To try
- `AddPrefab()` in `OnStart()`: do the new cars start in the same frame, and are they at the right place in the first picture?
- How long the first copy takes, because its meshes and textures are loaded only then. If it is visible, it becomes a limit in the chapter.
- The gap that makes level 3 possible in each random case.
- A list with 1000 numbers: time per frame in the inspector.

## Open
Nothing.

## Results (code, 2026-12-29)
Tests: 378 cases, 15095 assertions, Release and Debug. 16 new cases in `Tests/src/ListFieldTests.cpp`. The InstalledEngine test passes, and DuckDuckRun builds with the installed engine.

| Tried | Result |
|---|---|
| `AddPrefab()` in `OnStart()` | The cars are there, at their places, and drive |
| First copy of a car | 32 ms, because its model is loaded only then. Each other one about 0.1 ms. Lanes start with the level, so nobody sees it. A limit for prefabs that appear in the middle of a game |
| Random traffic, gaps of 4 to 8 m | A search over cells and time found a way across in all of 200 random levels, in 4.7 s at most. With 3 to 6 m also in all, up to 11 s |
| A list with 1000 numbers | 0.08 ms per frame for the whole inspector. Only visible lines are drawn |
| Add, remove, drag, drop from the hierarchy, different lengths, mark, revert, missing prefab, scene field, saving | work by mouse |
| Level 2 to level 3 through `Next` | works. For the test, code moved the duck |

Different from the plan:
- No option that folds long lists. Drawing only the visible lines makes it needless, and the state of each list is remembered. Instead, an option counts from zero, as in the code.
- `Reset to Default` is not there for single elements, and not for lists of meshes, materials and other assets. `Remove All Elements` is.
- "Insert" is "Insert Above", and there are "Move to the Top" and "Move to the Bottom".
- A prefab is not a new mark in "Missing Prefabs" if only a field points to it. The field says "missing". Use Another File changes such fields together with the copies.

Found while testing:
- A drop area over both columns of a table needs a clip rectangle of its own. Otherwise, only the column with the value counts.
- `SameLine(x)` adds the start of the column in a table, so the button Add was outside of the picture.

Not tried: Windows, the lists in the old inspector of the Sandbox, playing level 3 by hand.
