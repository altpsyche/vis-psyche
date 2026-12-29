# Ch 70e: Undo System

Status: done

## Goal
Ctrl+Z and Ctrl+Y work for everything that the editor can do with a scene: values, entities, the tree, components, lists, changes in copies, materials, and prefab files. A panel shows all steps with names. The idea to keep: **an action does not have to know how to go back. It is enough to know how the scene was before.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Technique | User: compare the scene before and after an action. No command classes | About 30 places change the scene, and none can be forgotten. Unity and Unreal record states too. Measured: 0.8 ms to compare and 1.6 ms to restore with 468 entities, 9 and 17 ms with 4680 |
| 2 | Actions that write a prefab file | User: undo brings the old file back too. Not if another program has changed it since. Saving a scene is never undone | After Apply, the copies would keep the new values otherwise |
| 3 | Selection | User: no step of its own, but each step restores it | Ctrl+Z always changes something in the scene |
| 4 | Questions before deleting and removing | User: off by default, still an option. A line in the console says how many references were lost. The question before Apply stays | There is a way back now |
| 5 | How the history is shown | User: a panel with all steps, a click goes there. And names in the menu Edit | |
| 6 | Time of day in the editor | User: stands still while the game is stopped | It would change the scene in each frame |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| A | What a step stores | The part of the text that is different, before and after: from the first to the last different letter. The same for materials and prefab files. And the selection before and after |
| B | When a step ends | In the frame in which the mouse or key has done something and no widget is active any more. A whole drag, or a word typed into a field, is one step. Escape gives the old text, so there is no step |
| C | Changes without input | Belong to the last step, for example what a prefab update does one frame later |
| D | Names | From the comparison: "Range of Glow", "Moved Bench", "Deleted 3 entities". No action gives a name |
| E | How a state comes back | First prefab files, then values of materials, then the scene as text, by `SceneRuntime::RestoreScene()` as after a new build of the game |
| F | How long the history lasts | Until another scene opens. It survives Save, a new build of the game, and loading the same scene again |
| G | Limits | Option for the number of steps, 200 at first. The panel shows the memory |
| H | Keys | Ctrl+Z, Ctrl+Y, both can be changed. Held down, they repeat. Not while a widget is active. Text fields keep their own undo of ImGui |
| I | "Macros" of the roadmap | Not needed: one action is one step, whatever it changes |

## Review
Faults found, checked against the code:
- **The text of changed materials (70c) is not enough.** After Save, it is empty, although no value has changed. The history needs the values of each material file by itself, and a file that has just been loaded is no change.
- **Save writes materials into prefab files.** After Apply and Save, the file is not letter by letter what Apply wrote, and undo would blame another program. So only the entities of the file are compared and brought back. The values of materials stay with the materials.
- **A new object for a prefab brings new materials**, so the values that are not saved have to be written after the files.
- **After a new build of the game, a restored scene can have another text**, because a component has a new field. The differences would not fit any more. The history keeps its own text for each state, and compares the scene with the text right after restoring.
- **`SceneFiles::OnSceneLoaded()` marks a scene as saved.** A restored one is not. The star compares with the saved text, so going back to that state removes it.
- **The comparison waits half a second today.** Two quick actions would be one step. It has to run in the frame of the action.
- **Undo of Save as Prefab deletes a file.** Only if its contents are still what the step has written. Redo writes it again.
- **JSON stays inside of the engine**, so the engine describes the difference of two texts, and the editor makes a sentence of it.
- **The hour of the day runs in the editor too** if a scene has a day length: decision 6.
- **Large scenes**: the time grows with the number of entities. At 50,000, a click would take about 0.1 s. A limit of the chapter. A later version could compare only the entities that an action has touched.

## Left out
- Undo in play mode: 71c.
- Preferences, layouts, themes and the camera of the editor.
- A history that survives closing the editor.
- Keeping an undone branch after a new change.

## Work
Engine:
1. (Nothing to do: the time of day stands still since Chapter 66b. The plan was wrong here)
2. `DescribeChanges()`: what is different between two scene texts
3. `Assets`: the values of each loaded material file as text, and back
4. Bring back the entities of a prefab file, if they are still the expected ones

Editor:
5. `Core/History`: steps, differences, limit, selection. Without ImGui, with tests
6. `SceneDocument` and `SceneFiles`: compare in the frame of the action, and restore
7. `EntityCommands`: says which file it is going to write. No questions by default, lost references in the console
8. Undo and Redo in the menu Edit, with names. Repeated keys
9. `Panels/HistoryPanel`, its place in the layouts, options
10. Tests: each kind of action back and forth, random sequences, a changed file, a new build

Roadmap: row 70e and its notes, notes of 71b, 71c and 72 that expect commands, the row "Undo right after the inspector", and "macros".

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 70e-panel | The editor with the panel after several actions, undone steps in gray | Editor in the hidden display |
| 70e-before / 70e-undone | Deleted houses of the street, and the same after Ctrl+Z | the same, cropped |
| 70e-menu | Edit with the names of both steps | the same, cropped |
| 70e-apply | A prefab file after Apply and after undo, with all lamps | the same, cropped |

## To try
- Is there a flicker when the scene is restored? Meshes and textures stay loaded, but all entities are new.
- How large is the history after 200 steps in the street?
- Does each release of a button really give one step: number drag, slider, color, list order, tree, combo?

## Open
Nothing.

## Results
- Code and tests are done: `SceneChanges` and `RestorePrefabFile()` in the engine, `Core/History` and `Panels/HistoryPanel` in the editor. 11 new test cases, among them 24 kinds of actions back and forward, and 300 random actions and jumps.
- Different from the plan: opening the same scene again, or "Load the File" after another program has changed it, is a step of its own ("Loaded street"), so it can be undone.
- Different from the plan: a material in a prefab file goes back with the file, unless it was saved since then. Otherwise the file would not be the old one after undoing Apply.
- A material with other values than its step has left is overwritten in memory. Its file is only written by Save.
- Tab from one text field to the next ends a step. Without this, X, Y and Z were one.
- "Loaded 38 entities from street.scene" is only in the log for a file now, not for each undo.
- By mouse in the hidden editor: number drag, slider, color, list box, order in the tree, rename, Delete, Apply, Save as Prefab, held Ctrl+Z, click in the panel, an old layout. Each gave one step and went back. The lamp file was the same byte by byte after undoing Apply.
- No flicker: the three pictures after an undo have the same mean brightness (0.2625).
- Size: six deleted houses are 5 KB.
- Not tried by mouse: the order of a list field, a real new build of the game with steps in the history (a test covers the texts), Windows.
- Chapter written, six pictures taken. The reader's tree builds and passes its tests before each of the steps 2 to 8 and at the end.
- Measured (Release, street): writing the text 0.8 ms, comparing 0.06 ms, a new step 0.3 ms, 200 steps that move an entity 75 KB.
