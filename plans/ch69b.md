# Ch 69b: Editing Entities

Status: done (2026-12-29)

## Goal
The reader creates, deletes, renames, duplicates, cuts, copies and pastes entities in the editor. The idea to keep: **a branch of the scene is a text too, so the clipboard needs nothing but text.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Clipboard | User: the clipboard of the system, as JSON text | Works between scenes, projects and programs. The text is checked before pasting |
| 2 | Deleting without undo | User: a popup says how many entities go, including those below. A preference switches it off | Undo comes in Ch 70b |
| 3 | Place of a new entity | User: in front of the editor camera, rounded. Below a parent, at the parent. An option puts it at the origin | Seen at once |
| 4 | Create menu | User: empty entity, cube, sphere, plane, point light, sun, camera, sky, prefabs from a list, and Group (Ctrl+G) | "I want the editor to have a lot of options" |
| 5 | Cut | User: copy and delete at once, as in Godot and Unreal. References from outside get lost, the popup and the chapter say so | Works between scenes. Dragging keeps references |
| 6 | Names of copies | User: the next free number among the siblings (Duck, Duck 2), with a preference | Only the outermost entity of a branch |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| A | Text | The same JSON as a scene file, only with the entities of the branch. So Chapters 59 and 60 do most of the work, and the text of a whole scene file can be pasted too |
| B | New IDs | Before reading, each old ID in the text is replaced by a new one, also the IDs of parts (`UUID::Combine()` with the ID of the root). Then it is read like a scene. This also reaches references in components that nobody has registered |
| C | References to the outside | The text keeps the ID. If the scene has this entity, the reference still points to it, otherwise it is empty |
| D | Materials without a file | If the scene has the same one (same text), the copy shares it. Otherwise it becomes a new one |
| E | Duplicate | Also through the text, without the clipboard. `Scene::Duplicate()` knows only one branch, so references between two selected ones would stay with the originals |
| F | Place in the tree | Paste: after the main selected entity, with the same parent. Nothing selected: at the end. Paste Below (Ctrl+Shift+V): the last child of the main one. Duplicates come after the last selected original |
| G | Place in the world | If the scene still has the old parent, the copy first goes there with its numbers, and then moves like a dragged entity, with the same option Keep Place. Otherwise the numbers count at the new place |
| H | A single part of a copy | Can be copied and duplicated, and becomes an entity of the scene, as with `Scene::Duplicate()` |
| I | Refused, with a reason | Pasting a prefab whose file this project does not have (the scene could not be saved any more), anything below a Transient entity, copying Transient entities, other text |
| J | Active camera | Can be deleted, and the popup says so. A new camera becomes the active one if there is none. The menu gets "Use as the Camera of the Scene" |
| K | Where the commands are | A menu Edit, a menu Create, and the same on a right click in the tree. `Command` gets "is possible now". Delete and F2 do nothing while a text field is active; ImGui already does that for Ctrl+C, X, V |
| L | Rename | In the line itself: F2 or a second menu entry. Enter keeps it, Escape does not. An empty name is refused |
| M | After deleting | The next sibling is selected, else the one before, else the parent |

## Review
- **Parts of a nested copy have another ID when the copy stands alone.** Copying a street lamp out of a house prefab: its parts are called after the house, but the pasted ones after the lamp. Before writing, each part gets the ID that starts at the outermost copy inside the branch (`GetPartID()` with `fileOf`). Needs a test with a reference to such a part.
- **`WriteEntities()` leaves out all parts** except those of one given copy. Several selected branches can belong to different copies. New rule: a part is left out if its copy is written too. For scenes and prefabs, nothing changes.
- **Preference Keep Place and exact numbers.** Going from local to world and back changes the last digits. With G, a duplicate stays below its old parent and keeps its numbers exactly.
- **Cut does not ask**, because the clipboard still has everything. But references to it are gone. The status line cannot say that, so the popup of Delete names the number of references, and Cut asks only if there are any.
- **Delete key**: ImGui's `Shortcut()` lets Delete through while somebody types in the search. Needs `!io.WantTextInput`.
- **Meshes made by code** have no ID, so a text loses them. In the editor, only Transient entities have some, and these are refused.
- **New shapes** share no material. Otherwise, the inspector (Ch 70) would change all of them at once.
- **Group** refuses entities without a Transform, and parts of copies. The new parent stands where the first one was, below the same parent if all have the same one, otherwise as a root.
- **Undo (Ch 70b)** will need the text of a branch with its old IDs. This chapter adds nothing for it.
- **Prefabs from another project**: checked before anything is created, so a refused paste changes nothing.

## Left out
- Undo: Ch 70b. Colors, sizes, meshes: Ch 70. Changing parts of copies: Ch 69c. Dragging prefabs and models in: Ch 72.
- Making a prefab from an entity, unpack, apply, revert: Ch 70, with the controls for prefabs.

## Work
Engine:
1. `WriteBranches(scene, entities)` and `ReadBranches(text, scene)` in `SceneFile`, with tests: new IDs, references inside, outside and to parts, nested copies, materials, unknown components, wrong text.

Editor, in teaching order:
2. `Core/SceneEditing`: duplicate, delete, rename, paste, group, names with numbers, new entities. Tests without a window
3. `Command::IsPossible`, menus Edit and Create
4. `HierarchyPanel`: name field in the line, right click
5. Popup for deleting, options, `EditorApp`

Roadmap: row 69b complete, its two notes go away.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 69b-menu | Right click on the duck, with the menu Create open | Editor in the hidden display |
| 69b-created | A new cube in front of the camera, selected in the tree | the same |
| 69b-rename | Duck 2, and the name field in the line of the second copy | the same |
| 69b-paste | A street lamp from the street, pasted into the Sandbox | the same |
| 69b-delete | The popup with number and active camera. The Sandbox has no references between entities | the same |

## To check
- System clipboard with X11 and Wayland, in Wine, and after the editor has closed.
- Distance and rounding of a new entity: 5 m and half a meter to begin with. Decided by looking at the Sandbox and the street.

## Results (code, 2026-12-29)
- 18 new tests, 317 in all, pass in Release and Debug, and as a Windows build in Wine. The installed engine test passes.
- Tried in the hidden display: duplicate, group, rename (Enter and Escape), delete with mouse and keys, search, create menu, prefab, cut, paste, paste below, pasting into the other scene, wrong text, parts of a copy.
- **The menu commands are in a class of their own**, `EntityCommands`, as `SceneFiles` for File. `Core/SceneEditing` has the rest, without a window.
- **Duplicates stay with the parent of their original**, also if the selected ones have different parents (E and F said: after the last one).
- **Enter in the popup** first pressed the checkbox "Do not ask again" and deleted too, because the checkbox had the focus. Now Delete has it, and Enter counts for the popup only if nothing has the focus.
- **Renaming cleared the selection**: ImGui believes that the keyboard has left the list. `ApplyRequests()` leaves out this one request.
- **After deleting during a search**, a neighbor that the search hides is not selected, because the next Delete would hit it.
- **Clipboard on Wayland**: other programs can read it, but it is empty after the editor has closed. A clipboard manager can keep it. Copy and paste also work in the editor window in Wine. Not tried: X11, Visual Studio, a real Windows.
- `CountLoss()` also finds references in components that nobody has registered. The Sandbox has such ones in the editor.
