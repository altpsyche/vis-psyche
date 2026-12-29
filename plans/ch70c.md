# Ch 70c: Values of Materials

Status: done (code and chapter, 2026-12-29)

## Goal
The reader changes the values of a material in the inspector: colors with alpha, textures, roughness and the rest. The panel says who else uses the material, and Save writes it to the place that it comes from. The idea to keep: **a material belongs to nobody in the scene. Whoever changes it has to know where it lives and who shares it.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | One chapter for all field types, or two | User: two. 70c is about materials, with textures and colors with alpha. 70d is about lists and prefab references, with cars in DuckDuckRun. Undo becomes 70e | Lists and prefab fields have no user in 70c, and each chapter keeps one idea |
| 2 | When a material file is written | User: with Save. The star and the question before closing include materials. Closing without saving brings back the old values | Trying something out does not change a file that all scenes share |
| 3 | Materials inside of a prefab | User: they can be changed, and Save writes them into the prefab file | The change was visible before, and lost after loading |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| A | Where the values appear | A section of their own, "Material: brick", below Mesh Renderer |
| B | How they are described | With the same fields as a component (Ch 58), as FieldFile does for options (Ch 67c). `FieldValue` gets a color with alpha, a texture and the alpha mode |
| C | File format | Stays. The keys in the files, such as `baseColor`, are other names than those of the fields, and files are limited to possible values |
| D | Color or data | A texture field knows its `TextureUse`. The same image can be loaded for both |
| E | Several entities | The entities stay the targets of a change, and the field is found through their material. Counting from the start of a drag (Ch 70) makes it harmless that two entities share one material: it gets the same number twice |
| F | What counts as changed | A comparison of texts, as for the scene (Ch 67e). The engine keeps the text of each material file from the last time it was read or written. A value that goes back makes the material clean again |
| G | Who shares it | "Used by 12 entities", with their names in the tooltip, and "In the prefab ..." or "In the scene" as the place |
| H | Make Unique | As in the Sandbox (Ch 56b). In a copy, the new material is a change with a mark |
| I | Materials in a glTF file | Gray, because we do not write such files. The reason and Make Unique stand above |
| J | Materials in the scene file | Nothing to do. They are part of the text of the scene already |
| K | Texture field | A small picture, a larger one with size and path in the tooltip, and a list with search: the images of the project, textures of loaded glTF files, and None |
| L | A crash | The copy for a crash also holds the changed materials |
| M | Marks of Ch 70b | None for the values of a material. A mark says that a copy is different from its file, and a material is the same for all |

## Review
Faults found, checked against the code:
- **Hot reload would throw changes away.** `Assets::ReloadChanged()` puts the contents of the file into the material. If the material has unsaved changes, they stay, the console and the section say so, and the next Save replaces the file.
- **Applying one value would throw changes away too.** `WriteEntries()` (Ch 70b) loads the prefab again, with new materials from the file. It has to take over unsaved values. Applying a range must not write a roughness, so they stay unsaved.
- **"Don't Save" is not enough.** `Assets` keeps materials when another scene opens, so the changes would go on there. They have to be read from the file again.
- **The alpha mode is an `enum class`**, and `Choice()` wants an `int`. A cast of the pointer would not be allowed in C++. So the mode gets its own entry in `FieldValue`, and the compiler asks for it everywhere.
- **`SetValue()` forgets a kept reference** by the name of the component and the field. A value that is reached through a material must not do this.
- **`GetDefault()` makes a component** in an empty registry. For a material, it needs a new `Material`.
- **A prefab file that others change** while one of its materials has unsaved values: the file wins, because the list of materials can have another order. The console says so. This is a limit.
- **Ctrl+S with a scene that has no file** opens Save As. The materials are written only after that has worked.

## Left out
- Lists and references to prefabs: 70d, a new chapter.
- Undo: becomes 70e.
- Creating a material file, a preview on a sphere: 72b. A thumbnail for each image in the list: 72.
- Parameters that the shader declares: 83b.

## Work
Engine:
1. `FieldValue` with `glm::vec4`, `Texture` and `Material::AlphaMode`; builder functions; writer, reader and the old inspector
2. `GetMaterialType()`: the fields of a material
3. `Assets`: which material files have changed, saving and reverting them, reloading without losing changes
4. Prefab: changed materials of a file, writing and reverting them, `WriteEntries()` keeps unsaved ones

Editor:
5. `FieldPlace` through a material
6. Widgets for a color with alpha and a texture; images in `ListAssets()`
7. The section in the inspector: place, users, Make Unique
8. Changed materials in `SceneDocument`, the star, Save, the question, Don't Save, and the copy for a crash
9. Tests for 1 to 5 and 8

Roadmap: rows 70c and 70d, undo as 70e, the notes for 70c and 70d, and the total. No chapter mentions 70d yet.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 70c-material | The street with a wall selected, and the values of its material | Editor in the hidden display |
| 70c-before, 70c-after | A brick wall before and after its color and normal map change | the same, cropped to the viewport |
| 70c-texture | The list of images with a search | the same, cropped |
| 70c-shared | The line with place and users, with the tooltip | the same, cropped |
| 70c-prefab | The bulb of a street lamp in another color, on all ten lamps | the same |
| 70c-save | The question before closing, with the names of the changed materials | the same, cropped |

## To try
- Time for comparing all loaded materials, twice per second. If it is more than the 1 ms of the scene, compare only those that the inspector has shown.
- Pictures in the fields: does the sRGB texture look right in ImGui, and is up up?
- An alpha below 1 on an opaque material moves the object to the transparent pass. Does the slider make a visible jump?

## Open
Nothing.

## Results (code, 2026-12-29)
Tests: 362 cases, 14907 assertions, Release and Debug. 10 new cases in `Tests/src/MaterialEditingTests.cpp`.

| Tried | Result |
|---|---|
| Comparing all materials (street scene) | at most 0.07 ms, twice per second |
| Drawing the inspector with a material | 0.08 ms per frame |
| Pictures of textures | upright, colors as in the file |
| Alpha below 1 on the road | visible at once, although the mode is Opaque |
| Close question, Don't Save, crash and Restore, Back to the File | work by mouse; files untouched until Save |
| Material inside of `barrier.prefab` | one line of the file changes |
| `facade_brick.material` | only the value changes, but lists such as baseColor get one number per line |

Added while testing:
- Long asset names show their end ("..._facade_brick_nor_gl_1k.jpg"). Files of one set differ only there.
- A material without a file of its own shows its name instead of "In the scene", which was wrong inside of prefabs.
- `Choice()` takes the owner of the member as its own template parameter, like `Field()`. Otherwise options in a base class do not compile.
- `VizEngine::FindMaterialFile()` in `Prefab.h` says where the values of a material are saved.
- After a rebuild of the game, the scene counts as unsaved only if the scene itself had changes. The copy for a crash is written before.

Not tried: Windows, the material fields in the old inspector of the Sandbox.
