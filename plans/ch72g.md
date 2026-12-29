# Ch 72g: Materials

Status: done

Belongs together with [ch72h](ch72h.md). Both are built, written and delivered at once.

## Goal
The reader clicks a material file in the asset browser. The inspector shows its values and a preview that can be turned, also if nobody in the scene uses it. Fields and lists show pictures. A material from a model or from the scene becomes a file.

The idea to keep: **a value belongs to a file, not to the object that you found it on.**

## Facts from the code
- `InspectorPanel::DrawMaterial()` (Ch 70c) needs entities with a component that points to the material. A material that nobody uses cannot be shown.
- `History` compares the texts of all loaded materials, so undo already works for a material without users.
- `SceneDocument` keeps every changed material in memory, so unsaved values survive `RemoveUnused()`. Ctrl+S saves them. The question before quitting lists them.
- `Assets::Rename()` forgets all materials. Pointers to them are old afterwards.
- A texture field already shows its picture (Ch 70c). Materials, meshes, models, prefabs and skies do not, and the list of the picker shows names only.
- `Previews::Get()` (Ch 72b, 72c) gives a picture for each asset ID, and makes missing ones in quiet moments.
- `Studio` can exist twice: scene and view belong to the object, their names need not be unique.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Where is a material file edited? | In the inspector, instead of the entity. Several at once | User. Unity and Godot do it |
| 2 | Pictures in the picker? | In the list and in the field, with a preference | User |
| 3 | Materials of a model | "Save as Material File...", also for materials of the scene | User |
| 4 | Entity or material? | What was clicked last. The lock keeps either one | Derived from 1 |
| 5 | How do the fields work without an entity? | A small scene that nobody sees, with one entity for each material. All widgets, mixed values and drags stay as they are | Derived. No second kind of field |
| 6 | Preview | A second `Studio`, 512 pixels, turned with the mouse. Ball, cube or plane | Derived. The first one is busy with the browser |
| 7 | Saving | Ctrl+S as before, and a Save button for these files only | Derived |
| 8 | Who gets the new file? | A material of the scene becomes the file, so all its users follow. One from a model or a prefab is copied, and only the selected entities get it | Derived from Ch 56b and 70c |

## Review
- **The same material clicked twice.** Material, entity, the same material again: the selection of the browser does not change, so comparing it is not enough. The browser reports the click.
- **Ctrl+Z must not switch the inspector.** After an undo, the selection of entities is set again. Only a selection with other contents counts as a new one.
- **Beginning a drag must not switch it either**, or a texture could not be dragged into a field of the entity. The browser selects when the button goes up, so this works already. It needs a try.
- **Old pointers after `Assets::Rename()`.** The hidden scene asks `Assets::GetMaterial()` again in each frame and compares.
- **`NumberChange` remembers its entities during a drag.** So the hidden scene is only made again when other materials are chosen.
- **The users of a material** are counted in the open scene, not in the hidden one. "Who Uses This?" (Ch 72d) knows the other files.
- **A material inside a model** is shown too, but grey, with the button to save it as a file.
- **Pictures in the picker** are asked for only for visible lines, so a list with 1,000 textures does not load them all.
- **While the game plays**, a changed material is put back at the end (Ch 71f). Same rule here, but no file is written.

## Left out
Shader parameters (Ch 83b). A preview on your own model. Other kinds of assets in the inspector.

## Work
Editor: `Core/MaterialEditing`, `Core/Studio` (shape), `Panels/InspectorPanel`, `Panels/AssetPanel`, `Panels/Picker`, `Panels/FieldWidgets`, `EntityCommands` or `FileCommands` (save as file), `EditorApp`. Tests.

Steps: 1 pictures in fields and lists, 2 materials without an entity, 3 the click in the browser, 4 the preview, 5 save as a file.

## Images
| Name | Shows |
|---|---|
| 72g-inspector | A material file in the inspector with its preview |
| 72g-shapes | Ball, cube and plane |
| 72g-picker | The list of textures with pictures |
| 72g-several | Two materials at once, with a dash for different values |
| 72g-file | A material of a model, saved as a file and changed |

## To try
- GPU time of the second studio, and whether it has to draw when nothing has changed.
- Height of the lines in the picker, 1.6 or 2 letters.

## Roadmap
72g Materials, 72h New Assets, Creating and Opening Projects becomes 72i, with all its notes. The note about the Sandbox moves to 72h. The note of Ch 83b about material controls of the Sandbox goes away with 72h.

## Results
- Lines of the picker: 2.4 letters, 9 at once. Name above, folder below it. In one line, both were cut off.
- The preview costs 0.19 ms per frame (Release, 1.11 ms instead of 0.93 ms for a whole frame at 1600x900 without VSync). It is drawn in each frame.
- Found while trying: meshes made by the engine (`builtin/...`) have no file. `AssetFiles::Look()` and `GetPictureFile()` asked for one, wrote an error twice per second, and all of them would have shared one picture on the disk. Both now treat them on their own.
- The history says "AO of 2 materials" instead of "2 entities".
- The hint at the preview goes away after the first turn, because it covered the ball.
- Tried in the editor: click on a material, an entity, the same material again, two with Ctrl, lock, undo (the inspector stays), drag of a material into a field of the entity, new name for the shown file, save as a file from a glTF model and from a material file, undo of that, play and stop, ball and cube and plane, picker with textures and meshes.
- Not tried: deleting the shown file in the window (a test covers it), saving a material of the scene that has several users in the window (a test covers it).
- The state at the end of this chapter is in the scratch folder `end72g`. What came after it belongs to Ch 72h.

## Open
Nothing.
