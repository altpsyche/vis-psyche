# Ch 72h: New Assets

Status: done

Belongs together with [ch72g](ch72g.md). Both are built, written and delivered at once.

## Goal
The reader makes materials, scenes and prefabs in the asset browser. A downloaded set of textures becomes a finished material with one command. An entity becomes a prefab with a drag. The Sandbox loses the panels that the editor has replaced.

The idea to keep: **a new file is made where you look, and gets its name afterwards.**

## Facts from the code
- "New Folder" (Ch 72d) makes the folder with a free name and then starts to rename it in the tile.
- `MakeNewScene()` (Ch 67e) fills any scene, also one that is not open.
- `SaveAsPrefab()` (Ch 60) makes a file, and turns the entity into a copy. `CheckNewPrefab()` refuses copies and their parts.
- `History::WillWrite()` lets undo take a new prefab file back.
- `MetallicRoughnessTexture` reads roughness from green and metallic from blue. There is no slot for a single map of each.
- Texture names in the project: `_diff`, `_nor_gl`, `_rough`, `_arm`, `BaseColor`, `OcclusionRoughMetal`, `_col`, `_nrm`, `_orm`, `roughmetal`, `albedo`.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Prefabs | Drag entities onto a folder. The menu entry stays. No empty prefabs | User |
| 2 | New Scene | Writes a file with sun, sky and camera into the folder, then its name. The open scene stays. Materials work in the same way | User |
| 3 | Texture sets | New Material with selected pictures finds the slots by the names | User |
| 4 | Sandbox | Its panels for objects, prefabs and materials go, as the last step | User |
| 5 | Two chapters | Delivered together | User |
| 6 | Several sets at once | One material for each set, grouped by the name before the ending | Derived |
| 7 | Values with maps | Roughness 1. Metallic 1 with a map for metallic, otherwise 0 | Derived. The maps are multiplied with them |
| 8 | Scenes in the Sandbox | The list to open one stays, the button to save goes | Derived. Without the list, it could show only one scene |

## Review
- **A gray roughness map** has the same number in blue. With Metallic 0, it does nothing there. Right.
- **A single map for metallic** has no slot. It is left out, and a message says so. Joining two pictures would write a new file, which belongs to a texture tool.
- **Normal maps for DirectX** (`_nor_dx`) have green the other way round. Used as they are, dents become bumps. They are left out, with a message.
- **Words, not pieces of words.** `normal` must not be found in `abnormal_wall`. The name is divided at `_`, `-`, spaces and capital letters. Sizes such as `1k` are skipped.
- **Nothing is recognized.** One picture alone becomes the color. For several, the first one without a known ending does.
- **Several entities dropped**: only the outermost ones, or a child would become a prefab inside of the one of its parent.
- **Undo of the drag** deletes the prefab file and brings the entity back. New materials and scenes are only files, as a new folder is, so undo does not touch them.
- **Entities outside of a prefab** that a field points to: same behavior as "Save as Prefab...". It needs a try.
- **Removing Sandbox panels** goes against "code only accumulates", except where a later chapter replaces something. The editor does replace them. Check that the picking, the outline and the second view of the Sandbox are not used by a later chapter of the roadmap, and that the capture scripts of older chapters still run, because they use the tree of their own chapter.
- **Two chapters of code depend on each other** in one place: a new material is selected at once, so the inspector of 72g shows it.

## Left out
Empty prefabs, variants of prefabs, templates for scenes, joining maps, height maps.

## Work
Editor: `Core/TextureSets` (new, with tests), `FileCommands`, `Panels/AssetPanel`, `EntityCommands`, `Core/SceneDocument`, `EditorApp`. Sandbox: `SandboxApp.cpp`.

Steps: 1 new material and new scene, 2 texture sets, 3 prefabs by drag, 4 the Sandbox.

## Images
| Name | Shows |
|---|---|
| 72h-new | The menu of a folder with the new entries |
| 72h-set | Four selected textures, and the material that comes from them |
| 72h-prefab | An entity from the hierarchy as a new prefab in the browser |
| 72h-sandbox | The smaller settings window of the Sandbox |

## To try
- All texture names of the project and the ones of ambientCG and Poly Haven through the table.
- How many lines the Sandbox really loses.

## Results
- `Core/TextureSets` knows the names of Poly Haven, ambientCG, the glTF samples of the project and `roughness255`. ambientCG has the size in the middle (`Bricks001_1K-JPG_Color`). A name without a word before it (`color.png`) takes the name of the folder.
- A picture with an unknown name is the color of a set of its own. So `chair_label.jpg` gives a material too.
- Several sets: all of them are shown in the inspector, no name is asked for. One set or an empty material: its name can be typed at once.
- Height, thickness, opacity and specular maps are left out with the same message as DirectX normals and single metallic maps.
- Dropping on the empty area makes a prefab in the open folder. A folder below the mouse goes first.
- The reason why a prefab is not possible is at the mouse, in the text of the hierarchy line.
- The Sandbox has 293 lines less (1768 before, 1475 now). The list of entities stays as "Selection", because the outline and the shapes need a selected entity. Nothing there can be edited any more. Its button "Look Through This Camera" is gone too, the second view still offers every camera.
- Tried in the editor: a set of three textures, nine textures of a chair (5 materials), two sets with two maps left out, new material, new scene, prefab by drag, undo of it, a copy of a prefab refused, a drag while the game plays refused. The Sandbox starts with the smaller window.
- Also tried: opening the new scene, and a drag of two entities, which gives two files.
- Not tried: an entity whose fields point outside of the prefab, MSVC.
- Tests of both chapters: 517 cases, Release and Debug on Linux, 516 with clang-cl in Wine (the test of the trash is only for Linux). No warnings with -Wall -Wextra -Wpedantic.

- Found while taking the pictures: a prefab from a drag was not selected in the browser, because its list did not have the new file yet. `Refresh()` after `MakePrefabs()` repairs it.

## Open
Nothing.
