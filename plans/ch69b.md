# Ch 69b: Editing Entities

Status: grilling (starts after Ch 69 is written; the decisions below were made with it on 2026-12-28)

## Goal
The reader creates, deletes, renames, duplicates, cuts, copies and pastes entities in the editor. The idea to keep: **a branch of the scene is a text too, so the clipboard needs nothing but text.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Clipboard | User: the clipboard of the system, as JSON text | Works between scenes, projects and programs. The text is checked before pasting |
| 2 | Deleting without undo | User: a popup says how many entities go, including those below. A preference switches it off | Undo comes in Ch 70b |
| 3 | Place of a new entity | User: in front of the editor camera, rounded. Below a parent, at the parent. An option puts it at the origin | Seen at once |

## To check in the grill
- Engine functions for the text of a branch. New IDs for the copies, and references inside the branch have to follow, also those to parts of a prefab copy, whose IDs come from the ID of the root.
- `Duplicate()` keeps references to entities outside the branch, and shares materials without a file. A text loses both today.
- Deleting the active camera. `AddToPrefab()` refuses it already.
- Commands need "is possible now", and Delete, Ctrl+C and Ctrl+V must not work while a text field is active.
- `Scene::Duplicate()` puts the copy at the end. `Place()` (Ch 69) can put it after the original.
- Parts of prefab copies: refused until Ch 69c.
