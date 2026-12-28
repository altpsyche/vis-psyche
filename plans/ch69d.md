# Ch 69d: Missing Prefabs

Status: done (2026-12-29)

## Goal
The reader can open, change and save a scene while the file of a prefab is missing, and nothing gets lost. When the file comes back, or when the copies get another file, everything is in its place again. The idea to keep: **what we cannot read, we keep as it was, and write it back.** Chapter 59 did this for unknown components. Now it holds for copies, references and parents too.

## What gets lost today, if such a scene were saved
1. Own values of the copy: a placeholder has only a Name and a Transform, and `ReadDifferences()` changes only components that are there.
2. `"Parts"` of the copy, and of the parts of a missing prefab inside of another one.
3. References to parts: the field gets `entt::null`.
4. The parent of an entity of the scene that is below a part.
5. The camera of the scene, if it is a part.

That is why `CheckScene()` refuses to save. It also refuses new parts from `AddToPrefab()`.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | New parts | User: Add writes the file at once, after a question, and writes only this entity. No half-way state | Before Add, the entity is an ordinary one below the copy, and the scene saves it already |
| 2 | Another file | User: yes, for all copies of the missing prefab in the open scene | The usual reason is a renamed file |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| A | Copy | The placeholder keeps its whole entry as text. Writing starts from that text, and puts the current Name, Transform and Disabled over it. So it can still be moved, renamed, switched off and deleted |
| B | Materials in the entry | They are numbers in the list of the scene file, and the list gets new numbers at each saving. So the material fields of the entry are kept as pointers, and get their number when we write |
| C | Missing inside of another copy | `"Parts"` that the outer copy does not know are kept at its root in the same way, as long as something inside is missing |
| D | References | The field stays `entt::null`, so a game sees that nothing is there. The ID is kept next to it, in a component of its own |
| E | Not an empty entity as a stand-in | It would make all references valid, but a game that finds a target at the origin without components does the wrong thing |
| F | Parent and camera | Kept in the same way. `SetParent()` and `SetActiveCamera()` forget the old ID |
| G | When do we keep? | Only while a file is missing. If all prefabs are there, an ID that nobody has is an error in the file, with a warning, as today |
| H | Repair | `UpdatePrefabs()` no longer skips a copy whose old prefab was missing. It writes the kept entry and reads it on top of the new contents, as for each update. Then it looks for the kept IDs. Works while a game runs |
| I | `CheckScene()` | Goes, with `GetFault()`, "cannot be saved", and the exceptions in `KeepScene()` and in the copy for a crash |
| J | Editor | "1 prefab missing" in the color for warnings next to the name of the scene, the files in the tooltip. The inspector is in the engine, and only the Sandbox shows it until Ch 70: such a reference says "Missing" and not "None" there. Choosing None forgets it |
| K | Add to | A submenu like "Apply to", with one entry for each file around the parent |
| L | Refused | Unpack, Revert, Apply and copying of a copy with a missing file, with a reason, because we do not know what is in it |
| M | Version of the file | Stays 3. The format does not change |
| N | A broken file | The same as a missing one |

## Review
Faults found in the plan, checked against the code:
- **`GetPartChanges()` would throw.** It asks `Parts.at(id)` for the name of a deleted part, and a missing prefab has no parts.
- **The pink cube stays after the repair.** It is a child that is not a part, so `UpdateCopy()` keeps it as an entity of the scene. It needs a mark, and the repair deletes it.
- **IDs from two files.** While a prefab file is read, references have the IDs of that file. Only those of the scene may be kept, otherwise we would write the ID of another file into the scene. After the repair, the prefab file is read again anyway.
- **Unpack is possible today** if only an inner file is missing. The kept parts would have the wrong IDs afterwards, so it must be refused.
- **A value that equals the placeholder.** The Transform of the placeholder has defaults. If somebody moves the copy back to the origin, that is no difference, and the old position in the kept entry would win. So a field that is in the kept entry is always written.
- **Add must not write other changes.** `ApplyToPrefab()` writes the whole copy. Add takes the old text of the file and appends the new entries.
- **Tests of older chapters** that expect a refusal change: 60, 60b, 67e, 67f.

Limits for the chapter:
- An entity below a missing part has a place relative to it, so it stands somewhere near the origin until the repair.
- If a game sets a missing reference to another entity and back to nothing, the old ID is kept.
- Another file with other IDs (not a renamed one) takes over the values of the root, but no parts and no references. The question says how many are lost.

## Left out
- Renaming a file with all references in all scenes: Ch 72.
- Save as Prefab in the editor, single values: Ch 70.
- Copying a copy with a missing file.

## Work
Engine:
1. Kept entry at a placeholder: component, reading, writing, materials
2. Kept `"Parts"` for a missing prefab inside of another one
3. Kept references, parents and the camera
4. Repair in `UpdatePrefabs()`, pink cube
5. `UseOtherPrefab()` for all copies of a missing file
6. `AddToPrefab(scene, entity, copy)` writes the file; `PrefabPart::IsNew` goes
7. `CheckScene()` goes; tests

Editor, inspector and Sandbox:
8. `SceneDocument`, `Recovery`, `SceneFiles` without the fault; "1 prefab missing"
9. Inspector: Missing
10. Menu Prefab: Add to, Use Another File, with their questions

Tests: load, save and compare the text without a change for each of the five losses; the same with the prefab inside of another one; move, rename and delete a placeholder; own materials; repair, also while a behaviour runs; other file with equal and with other IDs; paste next to missing references; crash copy and new build with a missing prefab; Add for each level.

Roadmap: row 69d with Add to and Use Another File, both notes of 69d go, Ch 70 without Add to Prefab, a note for Ch 72 that Use Another File works for one scene.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 69d-missing | The street with pink cubes instead of lamps, and "1 prefab missing" with its tooltip | Editor in the hidden display, file renamed |
| 69d-reference | A reference in the inspector that says Missing | Sandbox in the hidden display |
| 69d-other | The question of Use Another File | Editor in the hidden display |
| 69d-repaired | The street afterwards, with the dark lamp from Ch 69c still dark | the same |

## To try
- All scenes of the Sandbox, with each of their prefabs missing in turn: load, save, bring the file back. The text must be the same as after saving with all files there. (Some scene files have an older version, so save them once first.)
- Time of `UpdatePrefabs()` in a frame without changes, with 1000 copies.

## Open
Nothing.

## Results
- 333 tests (9 more than before, and some older ones changed) pass in Release, Debug, and as a Windows build with Clang in Wine. The installed engine test passes.
- Both scenes of the Sandbox with each of the 11 prefabs missing in turn: the text is the same after saving without the file, after the file comes back while the scene is open, and after loading again. `lamps.prefab` was added to the sandbox scene, so that a prefab inside of another one is missing too.
- A repair takes 0.1 to 0.4 ms.
- Hidden display: name of the scene with tooltip, Use Another File for the ten street lamps, saving, Add to with a new cube, all by mouse. In the running Sandbox, the pink cube disappears, the lamp is back, and the duck looks at it again. The inspector says Missing.
- Found while building: a range-based for loop over a reference into a temporary JSON object. GCC warned.
- The question for Add has its own title and button, but is the same popup as for Apply (`###`).
- "1 prefab missing" is as old as the last comparison, so after a repair it goes away with the next movement of the mouse.
- Unknown at the time of planning: if two files inside of one copy are missing, the copy waits until both are back.
- A copy with a missing file that is made with Duplicate in the Sandbox keeps references to the parts of the original.
- In the editor window in Wine, Use Another File and Add to work. There, we saw that the new part was not selected any more after Add, because its ID changes. It is selected again now.
- Not tried: X11, Visual Studio, a real Windows. The time of `WriteSceneText()` was not measured again.
