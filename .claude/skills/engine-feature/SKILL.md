---
name: engine-feature
description: Implement the engine half of a VizPsyche chapter (C++, GLSL, Sandbox) from an approved plan, following the engine's conventions. Use when the user asks to build, code or implement a chapter's feature ("implement Ch49", "write the SSR code"), or to add a renderer feature, effect, pass or shader to VizEngine.
---

# Build an engine feature

Start from `plans/chNN.md` with the status `ready`. If there is none and the feature needs design decisions, use the `grill-chapter` skill first.

The code will be printed in a book, so the smallest clear version wins. Every line you add is a line the reader types.

## Conventions

- **Header comments.** A header names the chapter that introduced the file. A later chapter adds its own line: `// Chapter 48: Runs SSAO and passes the result to the lighting shaders.` Keep the older lines.
- **Comments** give the reason, in one or two lines of plain English, and point back to the chapter that explains more.
- **Additive.** Do not rename or remove what an earlier chapter teaches. If a rename cannot be avoided, that chapter changes in the same piece of work.
- **Nearest example.** `SSAOEffect` is the model for a screen-space effect: class shape, `IsValid()`, clamped setters, `OnResize()`, debug texture. Read it before you design a new one.
- **Exports.** Public classes use `VizEngine_API`.
- **Build files.** Add new `.cpp` and `.h` files to `VizEngine/CMakeLists.txt`.
- **Sandbox.** Use ImGui only through `UIManager`. The Sandbox cannot include `imgui.h`.

## Rendering checklist

- **Texture units.** The names are in `VizEngine/src/VizEngine/OpenGL/Commons.h`, and shaders repeat the numbers in `layout(binding = N)`. Search the shaders for the unit before you take it.
- **Feedback loops.** A pass must not read a texture that is attached to the framebuffer it draws into.
- **All three paths.** Forward and Forward+ get depth and normals from the prepass, Deferred from its G-buffer. Forward+ inherits from Forward, and Deferred from Forward+, so a change may belong in only one place.
- **Shared lighting.** `pbr_lighting.glsl` serves `defaultlit.shader` and `deferred_lighting.shader`. `instanced.shader` has a lighting model of its own.
- **Transparent objects** use the same shader as opaque ones and are not in the depth buffer. Switch off per-pixel screen-space inputs in `ExecuteTransparent()`.
- **State.** Restore depth test, blending, culling and the viewport after a pass.
- **Matching depth.** Shaders that draw the same object for a depth comparison need `invariant gl_Position` and the same calculation.
- **Failure.** A shader that does not load must leave a picture without the effect, not a black one.

## Test

```bash
cmake -S . -B build && cmake --build build -j
build/bin/Sandbox              # starts from any folder since Chapter 55
```

Run it and look at it. A build that passes proves little here. Check:

1. Each of the three paths, with the effect on and off. Off must give the same picture as before the change.
2. Resize, including 1x1 and 0x0, and switching paths while the effect runs.
3. No OpenGL errors in the log.
4. No new warnings with `-Wall -Wextra` in a separate build folder. Known ones come from `glad.c`.
5. Window sizes from about 240x180 to 4K. A constant that should follow the size of a pixel shows itself there.
6. Each guard, offset and test in a shader: remove it in a scratch copy and look. If the picture stays the same, the reader should not have to type it.
7. The special objects: instanced cubes, glass pane, the outline of the selected object.

Record GPU times and anything surprising in `plans/chNN.md`. The chapter needs both. State what you could not test, such as Windows.

Next step: the `write-chapter` skill. Do not commit unless asked.
