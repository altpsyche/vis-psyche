# Ch 69c: Changes in Copies

Status: done (2026-12-29)

## Goal
The reader renames, switches off, deletes and changes single parts of a prefab copy, and the scene keeps it. The idea to keep: **a copy is an untouched copy plus a list of differences, for each of its parts.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Split | User: two chapters. 69c: own values of parts. 69d: a missing prefab loses nothing | One idea each, easier to test |
| 2 | Deleting parts | User: yes, saved as a change. Revert brings the part back | Works as for any other entity |
| 3 | Commands | User: Revert, Apply and Unpack in a menu Prefab, also on a right click, and a mark for changed parts. Apply asks first | There is no undo yet |
| 4 | The prefab file changes while a game runs | User: all differences stay, also those made by behaviours | One rule. A hovering lamp does not take a new position from the file until the scene is loaded again. The chapter says so |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| A | File | The entry of a copy gets `"Parts": { "<ID in the prefab file>": { "Components", "Added", "Removed" } }`, the same three as for the root. `null` means that the part is gone. A copy without changes has no "Parts" |
| B | What to compare with | Each loaded prefab makes one untouched copy in a scene of its own, and keeps the JSON of each part. So values that an outer file gives to an inner copy are right without extra code |
| C | Nested copies | The same "Parts" in prefab files. Apply to the outer file now also keeps changes inside of inner copies |
| D | Name, Transform, Disabled of a part | Are differences like all others. Only at the root are they personal |
| E | Hidden fields of a part | Written only if they are different. At the root, they are always written, as today |
| F | Moving a part to another parent | Stays refused, with a reason. Unity does the same |
| G | A difference for a part that the prefab no longer has | Left out, with a warning |
| H | Revert | One part: all its values. Whole copy: everything, also deleted parts. Single values come with the inspector (Ch 70) |
| I | Apply | One menu entry for each file, from the inside to the outside. The question names the file and the number of copies in the scene. If the root has own values, a checkbox offers them |
| J | Mark | At a changed part, and dim at the root of a copy with changes inside. The tooltip lists the values. A preference switches it off |
| K | Version of the file | 3, because an older engine would lose the changes |
| L | Camera inside a copy | `MoveSceneCamera()` no longer refuses it |

## Review
Faults found in the plan, checked against the code:
- **Materials of inner prefabs.** `WriteDifferences()` compares materials by their number in the list of *one* prefab. A part of an inner copy has a material from the inner list, so number 0 could mean two materials. The comparison needs one list of the prefab and all prefabs inside.
- **A list of deleted IDs would be unsafe.** Pasting (Ch 69b) replaces each ID that is a value in the text. IDs of parts are therefore only keys, which it does not touch.
- **Deleting a part with others below** writes `null` for each of them. If the prefab later moves one of them to another parent, it stays deleted.
- **A deleted part cannot be reverted alone**, because it has no line to click on. It comes back with the whole copy.
- **Apply after an update.** `UpdateCopy()` compares with the old prefab, and then reads the differences on top of the new one. After Apply, they are equal, so they disappear at the next saving without extra code.
- **An inner copy that is pasted alone** is compared with its own file. So it also keeps what the outer file gave to it.
- **The Sandbox saves while the game runs.** Its scene file will contain the height of the hovering lamp. That is what "saved as it is now" already means for the root.
- **A text of the Sandbox is wrong afterwards:** "Changes here are lost without Apply to". It changes in this chapter.
- **Some tests of Ch 60b expect that changes get lost.** They change with this chapter.

## Left out
- 69d: a copy with a missing prefab, references to its parts, and new parts from `AddToPrefab()` that are not applied. `CheckScene()` still refuses both.
- Ch 70: single values, Add to Prefab, prefab controls in the inspector.
- Open a prefab alone in the editor: nobody has planned it yet. A question for Ch 72b.

## Work
Engine:
1. `Prefab`: JSON of all parts from an untouched copy, one list of materials
2. `WriteDifferences()` for any entity of a copy; "Parts" in `WriteEntities()`, `ReadEntities()` and `FillCopy()`; version 3
3. `UpdateCopy()` keeps the differences of the parts
4. `RevertPart()`, `GetOwnValues()` for parts, `GetChangedParts()`

Editor and Sandbox:
5. `CheckChange()` allows parts, `CheckMove()` still refuses them; camera; text in the Sandbox
6. Mark in the hierarchy
7. Menu Prefab, question before Apply

Tests for each step: untouched copies write nothing, values, names, switched off, deleted, nested copies, materials, references, update, revert, apply, paste.

Roadmap: new row 69d and its notes, row 69c, the total, notes for Ch 70 (Revert, Apply, Unpack exist) and Ch 70b (undoing the deletion of a part changes the copy, because a part has no entry of its own).

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 69c-street | A street where one lamp is off and one house has lost its door | Editor in the hidden display |
| 69c-mark | Marks at changed parts, with the tooltip | the same |
| 69c-menu | The menu Prefab with one Apply for each file | the same |
| 69c-apply | The question before Apply | the same |

## To try
- All scenes and prefabs of the Sandbox: load and save must give no "Parts". This shows whether untouched copies are really equal.
- Time of `WriteSceneText()` for the street and for 1000 lamps, because the editor compares while somebody works. If it is too slow, compare only copies that can have changed.
- Whether the mark can be computed together with this comparison, instead of in each frame.

## Open
Nothing.

## Results (code, 2026-12-29)
- 7 new tests, 324 in all, pass in Release and Debug, and as a Windows build in Wine. The installed engine test passes.
- Twelve older tests changed. Six expected that changes of parts get lost, four that the editor refuses such changes, two contained the old version number.
- **Untouched copies are equal.** Sandbox and street give no "Parts" after loading.
- **Right after `SaveAsPrefab()`**, about 1 of 1000 parts with random angles counts as changed, because an angle comes back from the file with another last digit. After loading, it is gone. The editor has no Save as Prefab yet, so this is only a limit.
- **After Apply, a new material counted as a change**, because the part still had the old object. `ApplyToPrefab()` now replaces the materials of the parts too, not only that of the root.
- **A behaviour that removes a part while the prefab changes**: the part stays gone, before it came back.
- `CheckChange()` had nothing left to refuse, so it is gone, and so is `Loss::Fault`. `CheckMove()` has the reason itself.
- `RevertPart()` starts all behaviours of the copy again, as an update does.
- Times, release build: comparing the street (468 entities) about 1.1 ms, twice per second at most while somebody works. 1000 lamps with two parts each: write 4.3 ms, with all parts changed 5.5 ms. Update after a change of the file 9.4 ms. The marks need about as long as writing, only when the text is new.
- Tried in the hidden display: rename, delete, save, Apply, Revert, marks with tooltips, a nested copy with two files, right click.
- The menu Prefab, the question before Apply and the marks also work in the editor window in Wine. The Windows build writes files with Windows line endings, as before, so Git may show every line of an applied prefab as changed.
- Not tried: X11, Visual Studio, a real Windows.
