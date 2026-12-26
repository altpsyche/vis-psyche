# Ch 60b: Editing Prefabs

Status: ready (reviewed by a second agent, approved 2026-12-26)

First half: `plans/ch60.md`. The decisions 3, 4 and 5 there are built here.

## Goal

The reader changes one lamp, presses "Apply to Prefab", and all lamps in the scene change. A change of the file in a text editor does the same. A prefab can contain other prefabs.

The one idea to keep: update what exists instead of replacing it, and nobody who points to it notices.

## Decisions

| # | Question | Decision | Why |
|---|---|---|---|
| 1 | When do copies follow the file? | At once | See Ch 60 |
| 2 | What does "Apply to Prefab" write? | Only the entities inside the copy. "Apply Root Values" writes the own values of the root too. `Name`, `Transform`, `Disabled` and hidden fields of the root are never written | Changing the color of a light must not give every lamp the speed of this one |

Decided without a question:

| Topic | Decision |
|---|---|
| Who updates | A function that takes the scene, called by the Sandbox once per frame before `UpdateWorldTransforms()`. A copy is old if its contents are not the object that `Assets` has now |
| How | An entity whose ID is in both versions keeps its handle. New parts are created, missing ones removed |
| Order of an update | 1. Compare the root with the old contents, that gives its own values. 2. Move entities of the scene below a missing part to the root of the copy, they stay where they are. 3. Remove missing parts, then saved components that are gone. 4. Read the new contents over the rest with `emplace_or_replace()`. 5. Apply the own values of the root, but with the `Transform` that it has after step 3. 6. Attach all parts again in the order of the file, then the entities of the scene |
| Entities of the scene below a copy | Apply leaves them out. "Add to Prefab" at such an entity makes it a part first, with the ID that fits. The active camera is refused |
| Revert | The outermost copy is read again from the file. Own values of the root go, except its name, place, on/off and hidden fields |
| Nested copies | A nested copy is a part with a link. Its own values are in the outer file. Computed IDs go through all levels. The panel has one line with Apply for each file, from the inside to the outside. Revert and Unpack only for the outermost copy |
| Prefab changed that is inside others | `Assets` gives new contents to every prefab that contains it, so the rule for old copies stays the same |
| Circle | Refused when loading, saving, applying and adding, with a message |
| First entity of a prefab file is itself a link | Refused. "Save as Prefab" on a copy stays refused too |
| File with an error | The copies stay as they are (Ch 57) |
| Missing file comes back | "Load Scene", as in Ch 60. The pink cube does not turn into the lamp by itself |

## Review

| Finding | Consequence |
|---|---|
| Destroying and creating the parts would break handles, the selection and the entities of the scene below them | See "How" |
| `Scene::Remove()` on a missing part also destroys entities of the scene below it, even the camera | Step 2 of the order |
| `OnHoverRemoved()` moves the object by its old offset. After the new values are read, that is wrong | Remove first, then read. At the root the correction stays: a component that the file drops corrects the `Transform` in step 3, and step 5 keeps that one |
| Removing a `Transform` also removes the `Hierarchy` | It is replaced, never removed and added |
| "Not in the file" is also true for `Transient` and `Instances` | Only types that are saved are removed. `UnknownComponents` is cleared and read again |
| `SetParent()` does nothing for the same parent, and refuses a swap of parent and child | All parts are detached before they are attached |
| Unpacking a nested copy alone gives two lamps with one ID after loading, because the outer file still has it | Only the outermost copy |
| Taking entities of the scene along with Apply would put a duck at every lamp | "Add to Prefab" |
| After Apply the entities still use the old material objects, which would then count as own values | They get the objects of the new contents, as after "Save as Prefab" |
| Applying to `lamps.prefab` does not write a change of the bulb in a nested lamp, and the update resets it | The panel says which file a part belongs to. Named as a limit |
| "Enable Normal Maps" takes maps out of materials | Apply is off while the switch is off, as Save Scene |

Limits that the chapter names: an update resets changes in other copies that were not applied. Lamps start their movement again and are then in step. Apply saves the momentary height of a moving part, position and offset fit together. A new scale of the root is only possible in the text file. After "Add to Prefab" and Apply, the scene has to be saved too, or the entity exists twice.

## Left out

- Undo of Apply (Ch 73), a warning about changes that were not applied, overrides of parts (Ch 70)

## Work

Engine: `Prefab.h/.cpp`, `JsonFiles.h`, `ComponentFile`, `SceneFile` and `Scene::Duplicate()` (levels), `Assets`. Sandbox: buttons, call per frame, "Add Three Lamps", new `assets/prefabs/lamps.prefab`.

Steps: 1. Notice an old copy. 2. Update in place. 3. Apply and Revert. 4. A prefab in a prefab. 5. Updates through the levels.

Tests: handle and reference survive an update. Part added, removed and moved in the file. Entity of the scene and camera below a removed part. `Hover` removed in the file, at a part and at the root. Own value of the root stays. A reference between two parts and one into a nested copy, through Apply. Root values only on request. Duplicate of a nested copy. Circle. Broken file changes nothing. Reload after `RemoveUnused()`.

Roadmap: Ch 65 takes over the call per frame. Ch 73 needs Apply as a command.

## Images

| Name | Shows | How it is taken |
|---|---|---|
| 60b-before, 60b-after | One lamp changed to blue, then all after Apply | Pair from one run |
| 60b-nested | The three lamps with different heights, object list open | `chapter-images` |
| 60b-panel | The lines with buttons at a nested part | `chapter-images` |

## To try

| Experiment | Decides |
|---|---|
| Change the file 100 times in one run | No leak, no OpenGL error, the duck still looks at the lamp |
| Update of 1000 copies | Time of that frame |

## Open

Nothing.
