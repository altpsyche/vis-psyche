# Ch 70b: Values of Copies

Status: done (approved 2026-12-29)

## Goal
The reader sees in the inspector which values of a prefab copy are different, brings one of them back, or writes one into the prefab file. A list shows all changes of a copy, and a single deleted part can come back. A new prefab comes from the menu. The idea to keep: **a value in a copy has two origins, the copy and the file. A mark says which one counts, and a value can move in both directions.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Reset button in a copy | User: back to the prefab. It appears only when the value is different from the file. The default stays in the right-click menu | The more frequent wish in a copy. The tooltip says which one it is |
| 2 | List of all changes | User: yes, in this chapter. A button in the header, such as "5 changes". Revert and Apply for each line, deleted parts come back alone | Today a deleted part comes back only with the whole copy |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| A | Where the marks come from | `GetPartChanges()` also lists the values of the outermost root. The editor has the result already, and it is new only when the text of the scene is. So nothing is compared in each frame |
| B | Root of a copy | Name, Transform, Disabled and hidden fields stay personal (Ch 60b): no mark, no Revert, no Apply. The hierarchy now marks a root with other own values too |
| C | Look of a mark | A bar in the accent color at the left of the row, and the label in the accent color. The tooltip shows the value of the file |
| D | Components | One that only the copy has is marked at its header. One that the copy has lost is a dim line, "Point Light (removed)". Revert and Apply work for both |
| E | Header | Name and switch of a part have a mark and the same menu |
| F | Reverting a value | Reads the one value of the untouched copy into the component. Unlike Revert Part, the behaviours go on |
| G | Applying a value | Changes one value in the text of the file. All other lines stay as they are |
| H | Inner copies | One menu entry for each file, from the inside to the outside, as in the menu Prefab |
| I | Question before Apply | Shows the file, the old and the new value, and how many copies follow. "Do not ask again" is an option, as for deleting |
| J | Several selected entities | A mark if one of them is different. Revert works for all, Apply only for one entity, because each could bring another value |
| K | Save as Prefab | In the menu Prefab: folder and name, never over an existing file. Only the main entity. If it is a copy or a part, the reason is shown |

## Review
Faults found in the plan, checked against the code:
- **The angle after Save as Prefab.** Tested with 200000 random angles: 0.046 % come back from degrees with another last digit, so about 1.4 of 1000 entities with three angles. After one round trip, all of them are stable. `SaveAsPrefab()` therefore sends each angle through degrees once, and nothing counts as changed any more.
- **`ApplyToPrefab()` for one value would do too much.** It writes all parts again from the scene. `ApplyValue()` starts from the old entries, as `AddToPrefab()` does.
- **A part inside of an inner copy** has no entry in the outer file. Its value belongs into `"Parts"` of the entry of the inner copy, and into `"Added"` if the outer file has added the component.
- **A superfluous difference.** If the applied value is the one that the inner file has anyway, the outer file must lose its entry. Otherwise it would not follow the inner file any more.
- **The outer file can win.** If desk.prefab has its own value for a lamp, writing into lamp.prefab changes nothing here, and the mark stays. The question says so.
- **References.** In the file, a reference is an ID of that file. One that points out of the copy cannot be written, and Apply says why. Reverting a reference to a deleted part gives an empty field.
- **Materials without a file** are numbers in `AllMaterials`. Reverting has to use that list, and applying `Materials` of the target file.
- **A deleted parent.** `RemoveParts()` takes everything below it along. Bringing back a part also needs its deleted parents.
- **`PartChanges::Gone` has only names.** Restoring needs IDs, so the type changes.
- **The marks are up to half a second old.** A Revert on something that is equal already must do nothing.
- **Removing a component** by Revert needs the same check as in Ch 70, for example for the lens of the active camera.
- **A modal question over the open list.** The list closes when Apply is chosen. Revert leaves it open.

## Left out
- Undo: 70d. Both directions become commands there. The one that writes a file needs the old text.
- Applying the values of several entities at once.
- Values of a material: 70c.
- A prefab as a variant of another one, and opening a prefab alone. The second is a question for Ch 72b.

## Work
Engine:
1. `GetPartChanges()` with the root, and IDs for deleted parts
2. `GetPrefabValue()` as text, `RevertValue()`, `RestorePart()`
3. `CheckApply()`, `ApplyValue()`
4. Angles in `SaveAsPrefab()`

Editor:
5. Marks, button, tooltip and menus in the inspector, also for components and the header
6. Question before one value is applied, with its option
7. The list of changes
8. Save as Prefab with folder and name
9. Tests for 1 to 4, and for the texts of the list

Roadmap: row 70b gets the list and deleted parts, the two notes for 70b go, and the note about commands for 70d names the new functions.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 70b-marks | A street lamp with two changed values and a component that only it has | Editor in the hidden display, cropped |
| 70b-revert | Before and after the button of one value | the same, two pictures |
| 70b-apply | The question before one value is written | the same |
| 70b-follow | The street before and after, where all lamps follow one value | the same, two pictures |
| 70b-list | The list with changed and deleted parts | the same, cropped |
| 70b-save | Save as Prefab with folder and name | the same, cropped |

## To try
- Bar and colored label with all themes: is it visible without being loud?
- A material that is empty in the prefab: `FieldReader` has no case for that, while meshes and skies have one.
- Time of `GetPartChanges()` for the street with the roots. It was part of about 1 ms before.
- The list with 200 changes: scrolling and width.

## Results
Tried by mouse in the hidden display with the street, and with a lamp inside of another prefab:
- **All of the plan works:** marks, tooltip, menus, Revert, Apply for one value, components that are new or gone, a deleted part that comes back, the list, Save as Prefab, several entities.
- **Time:** 0.12 ms per frame for 423 selected entities, 0.05 ms for three.
- **The file of the street lamp changed too much at first.** `WriteEntities()` wrote all materials again, with all their values. `ApplyValue()` now takes the text of the file and changes only its entries. The comparison shows the value and the version number, nothing else.
- **The mark was invisible at first.** It is in the padding, and a table cuts everything off there. It needs a clip rectangle of its own.
- **The values jumped down** when the button with the number of changes appeared. It is always there now, and gray without changes.
- **A reference to a deleted part** is empty, so it counted as a change of its own and stayed empty when the part came back. `RestorePart()` forgets such changes.
- **Hierarchy:** the root of a copy has a filled mark now if it has own values, such as the two switches in the street.
- Without the correction of the angles, the test with 3000 entities fails.
- **Materials that are empty in the prefab** cannot happen: each surface needs one (Ch 70).
- `GonePart` lists only the topmost deleted part, not everything below it.
- **Folder and name of a new file** are fields of their own (`FilePlace`). Save As for scenes uses them too.
- 352 tests in Release and Debug.
- Not tried: a list with 200 changes, Clang and Wine, Visual Studio, real Windows.

## Open
Nothing.

## Chapter
- The example for Apply is the color of the lamps, not their range. A larger range is hardly visible in the picture of the street.
- The reader's tree was built and tested before steps 2, 6, 9 and 10, and complete. All tests passed.
