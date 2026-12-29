# Ch 72c: Thumbnails

Status: done

## Goal
Every file has its picture at once, also after a new start. Textures and skies get pictures too, scenes show what you saw when you saved them, and a file under the mouse is shown large.

Idea to keep: **a kept picture is only worth something if we know what it was made from.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Extras | User: pictures of scenes, large picture at the mouse | See `ch72b.md` |
| 2 | Place | Folder of the user, never in the project. File name: hash of the absolute path with the part | Roadmap, Godot |
| 3 | Size | User: 512 x 512 for all kept pictures. The last 100 stay in memory (1.4 MB each) instead of 300 | Large picture, and tiles on displays with two pixels per unit |
| 4 | Cleaning up | User: a limit for the folder, 500 MB, as an option. A thread looks at the start, and the pictures that were not used for the longest time go. Reading a picture sets the time of its file | GNOME does the same. The access time of the system is often switched off |
| A | Textures and skies | Read, made smaller and written in threads of their own, with `std::async` as in Ch 72, at most 4 at once. They never load the real texture | Only OpenGL needs the main thread. A queue with a lock belongs to Ch 79 |
| B | What a picture was made from | A small text next to the PNG: version, look, angle, and all files behind it with time and size | A material looks different when its texture changes. Godot checks only the file itself |
| C | How we find the files behind it | Read the text of the file: paths in a material, prefab or scene, `uri` in a glTF file. Then the same for each of them | No asset has to be loaded for it. Also ends a limit of Ch 72b |
| D | Scenes | Saving takes one more picture with the camera of the viewport, without grid, icons and outlines. It stays until the next save, also if another program changes the file | Godot does this |
| E | What waits for a quiet moment | Only loading a model, prefab or material. Kept pictures, textures and skies also come while the mouse moves and while a game plays | They do not stop the main thread |
| F | Textures inside a model | Pixels from the loaded texture, then the same way as a file | The model is loaded already when its parts are listed |
| G | Where the code goes | `Image` in the engine: read, shrink, write. `stb_image` is inside the engine library, and on Windows the editor cannot call it | |
| H | Tooltip | Large picture, path, pixels or triangles, size of the file | |
| I | Options | Keep pictures on the disk, large picture on or off, a button that deletes all pictures | |
| J | Time instead of contents | Another time or size means another file. After a `git checkout`, pictures are made again | A checksum has to read all files |

## Measured before the plan (Sandbox, one thread, -O2)
167 images, 151 MB, up to 2048 pixels wide: reading 1.6 s, making them smaller 0.5 s, writing PNG of 256 pixels 1.1 s. The slowest one 65 ms. Reading a kept picture: 0.8 ms. Kept pictures: 113 KB on average.

## Review
- **Models and skies are not loaded again** when their file changes (Ch 57). A new picture would show the old model and count as new. A picture is written to the disk only if none of its files is newer than the start of the editor.
- **`stbi_set_flip_vertically_on_load()` is global.** The main thread turns it on for skies, and a texture in the thread would be upside down. Each thread sets its own value with `stbi_set_flip_vertically_on_load_thread()`.
- `stb_image_write.h` is in `vendor/tinygltf`, but nothing compiles it.
- A picture with unsaved values of a material is not written.
- Two editors can write the same picture: first a temporary name, then rename.
- On exit, the program waits for the threads that still run, at most about 0.1 s.
- Two files can use each other (a prefab in itself). The search remembers what it has seen.

- **512 pixels, measured again:** reading and shrinking as before, writing 25 ms, a kept picture 424 KB, reading it 2.8 ms. So a new picture is shown first and written after that. 500 MB are about 1200 pictures.
- **A house uses many files.** Checking all files behind all visible tiles on the main thread could cost some milliseconds each second. The check runs in a thread too, and the main thread only gets the result.
- **The Preferences have no buttons.** "Delete All Pictures" goes into the menu of the panel, below the options.
- **No picture for a scene without one.** A scene that was never saved with this editor keeps its icon.
- **Rejected:** pictures in the folder of the project (git would see them), pictures inside the asset files as in the Unreal Editor (our files are text, or belong to others), a checksum of each file.

## Left out
- Loading models in the background (Ch 79)
- Pictures of sounds and other later kinds
- Pictures in fields and lists (user, Ch 72b)

## Work
Engine: new `Core/Image` (read with a largest size, also HDR, write PNG), `stb_image_write` compiled in the vendor file, a constructor of `Texture` from an image if necessary. Editor: new `Core/AssetFiles` (all files behind an asset, from their text), new `Core/PictureFolder` (name, text next to the picture, read, write, limit), `Core/Previews` (threads, order: kept picture, image in a thread, studio), `Studio` (512), `AssetPanel` (textures, skies, scenes, tooltip, options, button), `SceneFiles` and `ViewportPanel` (picture when saving), `EditorApp`. Tests: files behind an asset also in a circle, a picture that is too old, limit of the folder, shrinking, two spellings of a path.

Steps: 1. Images without OpenGL. 2. What a picture was made from. 3. The folder. 4. Textures and skies in threads. 5. Scenes. 6. The large picture. 7. A limit for the folder.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 72c-before, 72c-textures | Folder with textures: icons, then pictures | Editor, Chapter 72b and 72c |
| 72c-skies | Folder with skies | Editor |
| 72c-scenes | Scenes with their pictures | Editor, after saving |
| 72c-large | Large picture with pixels and size of the file | Editor, mouse rests on a tile |
| 72c-options | Options with the limit and the button | Editor |

## To try
- Time from the start of the editor until all visible pictures are there: with an empty and with a filled folder.
- 36,000 files: time in each frame, and the thread that checks.
- Number of threads: 1, 2, 4 and 8. Take the smallest one that is not clearly slower.
- Skies: which brightness shows both a bright and a dark one.
- Windows build in Wine: time of a file, renaming over an existing file.

## Results (engine and editor code, 2026-12-29)
**Changed against the plan**
- **No text next to the picture (B).** The file name is the hash of path, version of the method, angle, background and the stamp of all files. A picture that is too old has another name, so nobody finds it, and the limit deletes it later. One file instead of two, and nothing can be half old. After a `git checkout` and back, the first picture would even be found again if the time is the same.
- **Tooltip (H):** pixels, size of the file and "Uses 20 other files". No triangles: the editor would have to load the model, and the kept picture is there to avoid that.
- **One more option:** size of the large picture.
- **Opening another scene waits one frame after saving.** Otherwise the picture of the saved scene would show the next one.
- **A new file waits one second for its picture.** The engine loads a changed file up to half a second later, and Ch 72b could make the picture from the old one.
- `Texture.cpp` uses `stbi_set_flip_vertically_on_load_thread()` now, so the global value is not used any more, and `Image` needs no call.
- `PreviewList::Shrink()` never deletes a picture that is visible. More than 100 tiles at once would come again and again.
- Warnings are off for `vendor/stb_image/stb_image.cpp` (`-w`): `stb_image_write.h` gives 24.

**Numbers** (Release, Sandbox, time from the first missing picture until all visible ones are there)
| What | Empty folder | Filled folder |
|---|---|---|
| 21 materials | 0.68 s | 0.10 s |
| 11 prefabs, assets partly loaded | 0.53 s | 0.05 s |
| 24 textures, 1024 pixels | 0.10 s | 0.10 s |
| 8 models | 0.66 s, one frame of 145 ms | not measured |

- Threads, 24 textures: 1 = 0.40 s, 2 = 0.20 s, 4 = 0.10 s, 8 = 0.07 s. 4 stays.
- For small textures, keeping saves nothing visible, because at most 4 pictures arrive in each frame.
- `Update()` with 22 visible tiles: 0.02 ms on average, also with 36,000 files. The check of the files in its thread: 0.4 to 2.9 ms.
- Skies: the median of the brightness becomes 0.3, then Reinhard. Two rooms and an evening sky are all readable.

**Checked:** 484 tests in Release, Debug and as a Windows build in Wine. No warnings with -Wall -Wextra. Forward, Forward+ and Deferred in Debug without OpenGL errors. Saving in the question before another scene opens. A texture that another program changes: the material gets a new picture, which is not written. Turning, restart. Delete All Pictures. Textures while the game plays.

**Not checked:** the editor window on Windows. The limit only through its function, not with a folder of 500 MB.

## Roadmap
The row and the note of Ch 72c, and in Ch 72d: `AssetFiles` already answers which files are behind an asset, and "who uses it?" is the same question from the other side.

## Open
Nothing.
