---
name: chapter-images
description: Take, retake or place the pictures of a VizPsyche chapter as real captures of the reader's program, tools or RenderDoc. Use when a chapter needs images or screenshots, when a code change makes existing pictures out of date, or when the user asks for before and after captures for the book.
---

# Pictures for a chapter

Every chapter needs pictures, and every picture is a real capture of the Sandbox, the engine or a tool in use. **Never draw or generate one.** Flows are Mermaid blocks in the text, and they do not count as a picture.

`BOOK` is `VizEngine/docs/vis-psyche-docs`.

## Which tool

| Picture | Tool |
|---|---|
| Sandbox window, ImGui panel, any texture of the engine | `BOOK/build/capture.py` with a `Shot` in `build/shots/chNN.py` |
| RenderDoc window | `BOOK/build/frames.py` and `renderdoc_ui.py`. Needs RenderDoc 1.47 or later |
| Terminal, editor, window frame | `BOOK/build/terminal.py`. Linux only |

They rebuild the reader's code from the chapters, so the chapter text must exist first. They add capture code only to that copy. Never add engine code for a picture.

## Steps

1. **List what each picture proves.** Drop one that proves nothing. An effect needs an off and on pair.
2. **Add the shots.** Read `build/shots/common.py` for `State`, `View` and `Shot`, and `build/shots/ch48.py` as an example. A pair uses the same `View`, so that it lines up. Use `State(changes=...)` for a temporary change, and `texture=` to save a texture in full size.
3. **Take them.**
   ```bash
   python BOOK/build/capture.py 48 --list
   python BOOK/build/capture.py 48 --only 48-ssao-on --out <scratch>/shots
   ```
4. **Look at each file** with the Read tool. Can you see the effect without being told where it is? If not, change the camera or the setting, and tell the reader about the setting. Also check for panels that hide something, a wrong chapter state, and an object that is cut off.
5. **Copy** with `--copy` once they are good. It overwrites files in `images/`.
6. **Place them** in the chapter: `![alt text](../images/NN-name.png)`. The alt text describes what is visible. A sentence in the text says what to look at, and names every setting that differs from the reader's default. Pairs go in a two-column table.

## Rules

- Name: `NN-short-name.png`, and `42b-` for Chapter 42b. Less than 900 KB, in full color.
- No editing except cropping and placing two captures side by side.
- Nothing from a later chapter is visible. Only the finished scene in Chapter 0 may break this rule.
- No user names, home folder paths or other private details.
- Scene art up to Ch 56 comes from the Khronos samples in the `gltf-samples` submodule, as matching color, normal and ORM sets. From Ch 56b on, stones, bricks, houses and the street come from Poly Haven (CC0). They are in `VizEngine/assets/polyhaven`, which is not in the repository; Ch 56b, 60 and 65 show the downloads. No checker texture. Read the LICENSE.md of a model before using it, and avoid Sponza.
- If the default scene of the Sandbox changed, pictures of other chapters may be out of date, including `00-finished-scene.png` and `A-panels.png`. List them and ask before retaking many.
