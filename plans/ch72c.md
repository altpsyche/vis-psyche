# Ch 72c: Thumbnails

Status: grilling, continues after 72b

## Goal
Every file has its picture at once, also after a new start. Textures and skies get pictures too, scenes show what you saw when you saved them, and a file under the mouse is shown large.

Idea to keep: **a kept picture is only worth something if we know what it was made from.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Extras | User: pictures of scenes, large picture at the mouse | See `ch72b.md` |
| 2 | Place | Folder of the user, never in the project. File name: hash of the absolute path with the part | Roadmap, Godot |
| A | Textures and skies | Read, made smaller and written in one thread. They never load the real texture | Only OpenGL needs the main thread |
| B | Format | PNG of 256 x 256, and a small text next to it: version, look, size of the original, triangles, and all files behind it with time and size | A material looks different when its texture changes. Godot checks only the file itself |
| C | Scenes | Saving takes one more picture with the camera of the viewport, without grid, icons and outlines. It stays until the next save, also if another program changes the file | Godot |
| D | Large picture | In the tooltip, after the mouse rests on a file, with pixels or triangles | |
| E | Options | Large picture on or off, delete all pictures | |

## Review (so far)
- **Models and skies are not loaded again** when their file changes (Ch 57). A new picture would show the old model and count as new. A picture is written to the disk only if none of its files is newer than the start of the editor.
- **`stbi_set_flip_vertically_on_load()` is global.** The main thread turns it on for skies, and a texture in the thread would be upside down. The thread sets its own value with the `_thread` variant.
- `stb_image_write.h` is in `vendor/tinygltf`, but nothing compiles it.
- A picture with unsaved values of a material is not written.
- Two editors can write the same picture: first a temporary name, then rename.

## Open
Size of the folder after years: delete pictures whose file is gone? Details after 72b is built.
