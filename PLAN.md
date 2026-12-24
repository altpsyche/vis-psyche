# Fix plan: engine and book, chapters 0 to 48

Result of the review on 2026-12-24. All steps are done. Windows with MSVC is not tested, and nobody has looked at the pages on GitHub yet.

Reviewed at engine commit `fd8a58d`. Line numbers refer to that state and will move as fixes land, so search for the quoted name if a line does not match.

Path shorthand:

- `chapters/` is `VizEngine/docs/vis-psyche-docs/chapters/`, and `NN:line` is a line in the chapter `NN_*.md` there.
- `src/` is `VizEngine/src/VizEngine/`.
- `shaders/` is `VizEngine/src/resources/shaders/`.

## Decisions

| Topic | Decision |
|---|---|
| Licenses | MIT for both the engine and the book. |
| Emissive maps | Teach in Ch42b, and carry through the deferred path in Ch47. |
| Material map demo | `WaterBottle.glb` becomes a standard step in Ch42b. Flight Helmet stays optional. |
| Images | Every chapter gets at least one real capture from the Sandbox, the engine or the tools in use. No drawn image files. The 16 old images are deleted. See Step 7. |
| Flowcharts | Mermaid blocks inside the Markdown. See 7.2. |
| Book output | Only the Markdown files matter for now. Pandoc, PDF, HTML and EPUB are parked. See "Parked". |
| Git LFS | The two unused PNG files are deleted. See 6.4. |
| UI window cleanup, F2 preview removal | Stay in Ch50, as `ROADMAP.md:151` says. |

## Rules for every step

- Code is additive. Later chapters extend earlier code and never regress it.
- A chapter uses only APIs that exist at its boundary. No forward references.
- An engine fix and its chapter fix land together.
- Every chapter has at least one image. This includes planned chapters, starting with Ch49.
- A change to an early chapter can break the context lines of diffs in later chapters. After each edit, search later chapters for the changed lines.

## Order

| Step | Content | Depends on |
|---|---|---|
| 0 | Replay tool | none |
| 1 | Book build breaks | 0 |
| 2 | Sandbox sync, normal maps, glass, WaterBottle, emissive | 1 |
| 3 | Wrong behaviour in engine and book | 1 |
| 4 | Engine and book drift | 1 |
| 5 | Wrong statements in the book | 2, 3, 4 |
| 6 | Housekeeping | 2, 3, 4 |
| 7 | Real images in every chapter | 2, 3, 4, 5 |
| 8 | Final check | all |
| 9 | Teaching review of every chapter and picture | 8 |

Steps 0 and 1 come first because every later step is checked by replaying the book.

---

## Step 0. Replay tool

The replay builds the reader's code from the chapters. Steps 1, 2, 7 and 8 depend on it, and it is not in either repository. The review used a temporary script that a reboot deletes.

Write it again as `build/replay.py` in the book repository. It must:

- Read the chapters in the order of `INDEX.md`, up to a chosen chapter, and write into an empty folder outside the repositories.
- Handle the instructions the chapters use: Create, Continue, Update, Modify, Replace, "Update both file lists in", "Replace `OnRender()` in", and "Delete these functions from".
- Treat `...`, `// ...` and `# ...` inside a diff as a gap between hunks.
- Compare context lines without whitespace, and ignore `# NEW` comments.
- Report every hunk that does not match, and every hunk that matches in more than one place. Never skip one silently.
- Stop at a chapter boundary, then configure and build.

Some blocks are not diffs and need a rule or a manual edit: `05:36`, `05:338`, `05:362`, `05:394`, `05:483`, `06:302`, `09:435`, `13:349`, `14:233`, `15:247`, and `43:2133`. Many `VizEngine/CMakeLists.txt` diffs also fail on context lines, because the order of the file list differs. The tool may add the new files to the list by name instead, but should still report the mismatch.

---

## Step 1. Book build breaks

A reader following the text cannot build Ch46 or later until these are fixed.

### 1.1 Shader.cpp diffs use names the reader does not have

- **Where:** `46:244-342`, `47:114-141`
- **Defect:** The diffs use the engine's names. The reader's file comes from `10:173-262`, which differs:

| Diff uses | Reader has (Ch10) |
|---|---|
| `contents`, `input` | `line`, `file` |
| `shaderType` | `type` |
| `ShaderType::NONE`, `VERTEX`, `FRAGMENT` | `ShaderType::None`, `Vertex`, `Fragment` |
| `shaders` | `sources` |
| parser before the constructor | constructor first |

  The anchor comments "// Constructor that builds the final Shader" and "// utility uniform functions" do not exist in the reader's file either.
- **Fix:** Rewrite both diffs against the Ch10 file. Name the new enum value `ShaderType::Compute`. Then rename the engine's `Shader.cpp` to the Ch10 names so the two agree.
- **Check:** The hunks apply to the reader's file, and Ch46 and Ch47 each build.

### 1.2 Context lines the reader does not have

- **Where:** `45:499` and `46:350` (`Renderer.h`), `46:111` (`Light.h`, one-line `PointLight` constructor), `46:207` and `47:102` (`Shader.h` header comments)
- **Fix:** Take the context lines from the reader's file at that boundary. At `46:350` the position is wrong too: the reader has the viewport methods between `DrawInstanced` and `private:`.

### 1.3 Sandbox includes anchored on a missing line

- **Where:** `45:799`, `46:1187`, `48:936`
- **Defect:** They use the `PBRMaterial.h` include as context, which the reader's Sandbox does not have. Skipping the hunk causes incomplete type errors.
- **Fix:** Anchor on an include that exists in the reader's file.

### 1.4 Submodule pins are reset by CMake

- **Where:** `16:14-15`, `18:14-15`, and the table row at `18:225`
- **Defect:** The Ch3 CMake code runs `git submodule update` during configure. This resets a manual `git checkout <tag>`. Ch18 then fails, because the newest tinygltf no longer has `tiny_gltf.h`.
- **Fix:** After the checkout, add `git add VizEngine/vendor/imgui` in Ch16 and `git add VizEngine/vendor/tinygltf` in Ch18. Explain that staging records the commit the update returns to. Correct the row at `18:225`.
- **Check:** In a new repository, configure twice. Both submodules stay on the pinned commit.

**Step 1 is done when** the replayed book builds at every boundary from Ch45 to Ch48. Ch45, 46 and 47 were not compiled separately in the review.

---

## Step 2. Sandbox

The book's Sandbox after Ch48 is the target. Normal maps and the glass pane are already in the right chapters (Ch34 and Ch33). They are missing from the engine's `Sandbox/src/SandboxApp.cpp`.

### 2.1 Port the book's Sandbox into the engine

Do this last in Step 4, once. Steps 2.2 to 2.6 and Step 3 also change the Sandbox, so make those changes in the book first. Then replay the book to Ch48 and port the result. Follow the book's order for members, panels and includes.

| Missing in the engine | Taught in |
|---|---|
| `CreateBumpNormalMap()`, `m_BumpNormalMap`, `m_FlatNormalMap`, applied to ground, cube and sphere | `34:736-905`, `43:2247`, `43:2472-2513` |
| "Normal Mapping (Ch 34)" panel with the "Enable Normal Maps" checkbox | Ch34 |
| Startup sphere: position (-1.5, 0.2, -4), color 0.8 | Ch34 |
| Glass pane: position (0, 3, -2), scale (4, 4, 0.1), color (0.3, 0.6, 0.9, 0.4) | `33:208` |
| Camera `SetRotation(-0.3f, 0.0f)` | `24:124` |

### 2.2 Fix the glass pane texture (book)

- **Defect:** The loop at `24:132-138` gives the default UV checker to every object without a texture. The glass gets it too.
- **Fix:** In Ch33, give the glass a 1x1 white texture, made with the `Texture(const unsigned char*, int, int, int)` constructor from `20:257`. The loop then skips it. Tell the reader why.
- Do not leave the glass without a texture. The shader at `17:144` always samples `u_MainTex` until Ch37, so the glass would turn black in Ch33 to Ch36.
- **Check:** The pane shows a plain blue tint, sorts behind and in front of objects correctly, and works in all three render paths.

### 2.3 Mirrored plane UVs (engine and book)

- **Where:** `13:277-280`, `src/Core/Mesh.cpp:270-273`
- **Fix:** Swap U, so that u is 1 at x = -half and 0 at x = +half. Leave V alone. The default camera looks along +Z, so +X is on the left of the screen. Swapping V would also remove the mirroring, but the texture would appear upside down.
- Remove the `CreatePlane()` example at `34:156`. No mesh in the book is mirrored after this fix. Check Ch15 for text that depends on the old direction.
- Engine only: the pyramid base UVs at `Mesh.cpp:149-152` are mirrored. Copy `13:319-322`, which is correct.
- Low priority: sphere textures appear upside down (V is 0 at the top).

### 2.4 Scene values (engine and book)

| Problem | Where | Fix |
|---|---|---|
| Duck floats above the ground | `24:93`, `SandboxApp.cpp:64` | Use y = -1.2. The mesh starts at 9.93 units, times the scale of 0.02 gives 0.2, and the ground is at -1. The Ch19 duck uses scale 0.01, so -1.1 at `19:594`. |
| Scale slider minimum 0.1, duck scale 0.02 | `24:247`, `SandboxApp.cpp:526` | Minimum 0.001, speed 0.01 |
| Sun direction z is -0.3 from Ch24 on. `17:270` explains that a positive z lights the sides we see. | `24:114`, `SandboxApp.cpp:86` | Use +0.3, as in `17:245`. Check the Ch29 shadow framing after. |
| Glass pane rotates with all other objects | object rotation in `OnUpdate` | Keep the glass still. The book's loop starts at index 1 (`24:180`), the engine's loop skips by name (`SandboxApp.cpp:287`). Write the fix for the book's loop, in Ch33. |
| "Add Duck" drops metallic and the maps | Sandbox "Add Duck" | Copy the same fields as the startup duck, only from the chapter where each exists |
| `m_PBRMaterial->SetUseIBL(m_UseIBL)` in `OnUpdate` is not in the book. It makes the F2 preview follow the "Use IBL" checkbox. | `SandboxApp.cpp:310-314` | Add it to Ch43, after `43:2114` |

### 2.5 WaterBottle in Ch42b (engine and book)

No Sandbox object currently shows a metallic-roughness or occlusion map.

- **Asset:** `VizEngine/assets/gltf-samples/Models/WaterBottle/glTF-Binary/WaterBottle.glb`. 8.97 MB, CC0, one mesh. It has base color, metallic-roughness, normal, occlusion and emissive maps, and it loads correctly. DamagedHelmet was rejected because part of it is CC BY-NC.
- **Engine:** Copy the file in the `SandboxResources` target of `Sandbox/CMakeLists.txt`. Add it to the scene. It is about 0.26 units tall, so scale it up. Keep it clear of the sphere. Its glTF node has a 180 degree rotation around Y, which the loader ignores. Set it in the object's transform if the label should face the other way.
- **Book:** Make this the standard step in Ch42b. Keep Flight Helmet optional, and move it, because `42b:495` places it inside the sphere.
- **Check:** With each map switched off in turn, by a temporary change, the picture changes.

### 2.6 Emissive maps in Ch42b and Ch47 (engine and book)

The data path is half built. `Material` has `EmissiveTexture` and `EmissiveFactor`, and `PBRMaterial::SetEmissiveTexture` sets `u_EmissiveTexture` on slot 4. No shader reads it.

**Ch42b:**

1. Add emissive texture and factor to `SceneObject`, and copy them from the glTF material. The factor is a `vec3` without an upper limit. Add a drag control for it to the object panel.
2. Add the factor setter to `PBRMaterial`.
3. Sample the map in the forward lit shader and the F2 preview, and add `texture * factor` after lighting. Occlusion and shadows do not affect it.
4. Decode the sample in the shader with `pow(rgb, vec3(2.2))`, as for base color. The engine has no sRGB texture formats. The factor is already linear. Correct `42b:61` to say that base color and emissive hold colors.
5. Remove the "not sampled" limit at `42b:525` and update `42:1025`.
6. Set or clear emissive for every object, as for the other maps. Otherwise it leaks from one object to the next through the shared material.

**Ch43:** Do the same in the `RenderSingleObject` listing of `ForwardRenderPath` (`ForwardRenderPath.cpp:261-264`). If this is missed, emissive disappears when the reader reaches Ch43. The instanced path must keep building.

**Ch46:** Confirm that Forward+ gets emissive from the shared lit shader.

**Ch47:** Add a fourth G-buffer attachment, `GL_RGBA16F`, linear, holding emissive.

- Attach it in `DeferredRenderPath.cpp:66-100` and change `SetDrawBuffers(3)` to 4.
- The geometry pass does not use `PBRMaterial`. Add a `bindMap` call for the texture and set the factor there (`DeferredRenderPath.cpp:163-174`).
- `gbuffer.shader` writes `texture * factor`. `gbuffer_instanced.shader` writes zero.
- Bind it in the lighting pass on `TextureSlots::Emissive`, and add it after `ComputeLighting`.
- Add it to the G-buffer table and the debug views (`47:2023`).
- The diffs that remove lighting code from `defaultlit.shader` (around `47:851-969`) must include the new Ch42b lines.

Writing emissive straight into the HDR target was rejected. The lighting pass clears that target and draws over it, so this would need separate clears and additive blending.

**Ch48:** SSAO only scales the ambient occlusion inside `ComputeLighting`, so emissive is not darkened. No code change. Confirm it, and add one sentence.

**Ch41:** `41:731` and `41:781` promise emissive in Ch42. Point to Ch42b, without API names.

**Check:** WaterBottle's emissive areas match across Forward, Forward+ and Deferred, and bloom picks them up when the factor is raised above the threshold. The bottle's own values stop at 1.0 and the default threshold is 1.5 (`PostProcessPipeline.h:95`), so there is no bloom without raising the factor.

**Step 2 is done when** the replayed book shows all of the above. The engine and book Sandboxes must give the same picture once 2.1 is finished, at the end of Step 4.

---

## Step 3. Wrong behaviour in engine and book

Fix the code and the chapter together.

| # | Where | Defect | Fix |
|---|---|---|---|
| 3.1 | `38:1401-1407`, `38:1570`, `38:1582-1588`, `shaders/pbr_lighting.glsl` (`SampleEnvironmentWithFallback`, `SampleIrradianceWithFallback`) | The lower hemisphere fallback should brighten dark areas. With the supplied HDRI it darkens them: HDRI minimum luminance is 0.222, fallback is 0.154. | Apply the fallback only where it is brighter, or choose a value that suits the HDRI. Rewrite the explanation. The same functions are printed again at `47:365-410` and in the removed lines at `47:851-900`, which must match Ch38 exactly. |
| 3.2 | `38:1545`, `42:989`, `47:2000`, `shaders/pbr_lighting.glsl:231` and `:254`, `PBRMaterial.cpp:207`, `DeferredRenderPath.cpp:227` | The intensity slider goes to 2.0. When the blend factor passes 1.0, `mix` gives negative light. | Clamp `blendFactor` to 0 to 1 in both shader functions. Limit the slider and both C++ clamps to 1.0. Update the Ch47 copies as in 3.1. |
| 3.3 | `20:399`, `src/Core/Model.cpp:612-625` | A primitive without a material gets material 0 | Use an out-of-range index such as `SIZE_MAX`, so callers use the default. Check every caller of `GetMaterialIndexForMesh`. |
| 3.4 | `21:220-223`, `src/Core/Input.cpp:43` | Polls keys 0 to 511. 195 of these are invalid GLFW calls per frame. | Loop from `GLFW_KEY_SPACE` to `GLFW_KEY_LAST` |
| 3.5 | `23:331-348`, `src/Engine.cpp:79-94` | `OnDestroy()` can run twice, and `Shutdown()` can be skipped | One cleanup path that runs once on normal and failed exits |
| 3.6 | `30:700`, `30:793`, `38:781`, `38:829`, `38:909`, `CubemapUtils.cpp:192`, `:317`, `:399`, `:503` (four functions) | Viewport is saved after `Bind()`, so the wrong one is restored | Save before the first framebuffer `Bind()`. In `GenerateBRDFLUT`, `AttachColorTexture` also binds. |
| 3.7 | `13:184-199`, Ch43 `SetupMesh` (book only) | The index buffer is created before the new VAO, which changes the previously bound VAO | Follow the engine: VAO first, index buffer last |
| 3.8 | `20:375`, `Model.cpp:751` | The external texture fallback flips the image, because `Texture(const std::string&)` always flips (`Texture.cpp:13`) | Decode the file in `Model.cpp` with `stbi_load`, and pass the pixels to the data constructor from `20:257` |
| 3.9 | `19:47` | The comment does not match what happens for a model with 0 meshes | Make the comment and the return value agree |
| 3.10 | `Model.cpp`, `GetBufferData<float>` | Never checks `componentType` | Reject types that are not float, with a log message. The chapter that teaches the function changes too. |

Low priority:

- `17:170`: specular light is not switched off when the surface faces away from the light.
- HiDPI: the start-up viewport does not use `glfwGetFramebufferSize`. This was not reproduced. Confirm it before changing code.
- `4:16`: symbols are not hidden on Linux, since `CXX_VISIBILITY_PRESET hidden` is not set. Either set it or correct the text.

The loader test read 261 Khronos glTF files with no crashes. 20 loaded no meshes because `byteStride` is rejected, and 2 failed on unsupported image formats. The loader also never reads glTF nodes, so node transforms are ignored. State these three limits in Ch19. Supporting `byteStride` is optional.

---

## Step 4. Engine and book drift

### 4.1 Engine follows the book

| Where | Change in the engine |
|---|---|
| `ErrorHandling` (`06:222-292`) | Use the namespace version that logs and continues. The engine has a class that calls `exit(-1)` on HIGH severity and never enables `GL_DEBUG_OUTPUT`. |
| `src/Log.cpp:29`, `:39` (`05:291`, `05:299`) | Add `[%n]` to the pattern, and set the client level to trace |
| `Camera::SetFOV` (`14:142`) | Clamp to 10 to 120 degrees |
| `src/Core/Mesh.h:18-39` (`13:120`, `34:198`) | Add the `Vertex(glm::vec3 pos, ...)` constructor and the tangent and bitangent initialisers |
| `VertexBuffer` | Use `size_t`, as the book does |

### 4.2 Book follows the engine

| Where | Change in the book |
|---|---|
| `43:889-893`, `44:778-787` (`ForwardRenderPath.cpp:297-300`) | Add the `else` branch that sets `u_DirLightColor` to 0 for instanced objects |
| Ch19 (`Model.cpp:441-465`) | Teach glTF `COLOR_0` loading |

After Steps 4.1 to 4.3, port the Sandbox as described in 2.1.

### 4.3 Remove unused code

Search for callers again before each removal.

- `Texture::CreateNeutralLUT3D`, `BindTexture3D`, `DeleteTexture3D` (`Texture.h:4`, `:82-95`, `Texture.cpp:335-410`), replaced by `Texture3D`
- `u_Color` and the extra `Bind()` at `Scene.cpp:61`
- `glValidateProgram` at `Shader.cpp:186`
- `m_Intensity` and its setter in `Bloom` (`40:609-641`, `Bloom.h`)

If a chapter teaches the removed code, change that chapter too.

---

## Step 5. Wrong statements in the book

### Graphics facts

| Where | Correction |
|---|---|
| `7:78`, `7:118`, `7:156` | Line 78 says there are three types of buffer, but a VAO is not a buffer. Line 118: a VAO does not store the `GL_ARRAY_BUFFER` binding, only the buffer used by each attribute. Line 156: normalizing applies to integer data, and signed types map to -1 to 1. |
| `36:390-396` | The metal color values are linear, not sRGB |
| `37:853`, `39:1410`, `39:1418` | Missing gamma correction makes the picture dark, and applying it twice washes it out. These rows say the opposite. Move each to the other table. `39:1409` is correct. |
| `38:59` | The split-sum formula is not normalised |
| `39:484-497`, `39:1465-1508` | Auto exposure cannot work as written: the filter is `GL_LINEAR`, with no mipmap filter, and the average is never read back to the CPU. Keep the theory, remove the implementation section, and say that the engine uses manual exposure. |
| `39:110`, `39:129` | One says RGBA16F, the other RGB16F |
| `40:102` | The bloom threshold is applied before exposure |
| `44:366`, `LightManager.h:20` | Wrong std430 comment |
| `equirect_to_cube.shader:35-36` | Wrong comments |

### Text that does not match the code or the order of chapters

| Where | Correction |
|---|---|
| `37:113` | Forward reference to `SetupMesh` |
| `42:56`, `42:1785` | Promises Material Instances, which are not taught |
| `42b:522-525` | List of limits is incomplete. Rewrite after 2.6. |
| `43:919` | Says the material's variant map cannot hold a `mat3`. It can (`42:299`, `SetMat3` at `42:400`). The true reason is that transforms belong to the object, not the material. |
| `43:2646` | Says "no changes", but there are changes |
| `18:86` | Lantern is a poor choice of sample model |
| `19:652` | Claims more than the loader does |

### Smaller corrections

| Where | Correction |
|---|---|
| `1:57-67` | "Developer Command Prompt" gives the x86 compiler by default, but the expected output says x64. Use "x64 Native Tools Command Prompt for VS 2022". |
| `4:16` | Symbol export on Linux (see Step 3) |
| `8:175` | Passing a temporary is not a move. Since C++17 the object is built in place. |
| `8:247` | Containers fall back to copying only if the type can be copied. A move-only type such as `VertexBuffer` is always moved. |
| `23:806`, `23:957` | Calling `ImGui::` from the Sandbox does not give a second context or an assertion. The include path is private to the engine, so the first error is that `imgui.h` is not found. |
| `25:15`, `25:26` | GLFW calls the callbacks only inside `glfwPollEvents()`, once per frame. Events do not arrive between frames and are not independent of the frame rate. The real gain is that no key press or resize is missed. |
| `27:213` | Destroying an attached texture is defined in OpenGL, but the framebuffer no longer has a usable attachment. Not "undefined". |
| `27:433` | Drawing to an incomplete framebuffer gives `GL_INVALID_FRAMEBUFFER_OPERATION`. Not "undefined". |
| `30:464` | The direction is reversed. The shader turns a cube direction into equirectangular UV coordinates. |
| `30:733` | The comment says the cube is "seen from the inside". The triangles are counter-clockwise from the outside. |

---

## Step 6. Housekeeping

### 6.1 Licenses

- Replace the engine's `LICENSE` (GPL v3) with MIT. Git history shows one human author.
- Replace "All rights reserved" in the book's README with MIT. The `LICENSE` file there is already MIT.
- Third-party code and models keep their own licenses. Add WaterBottle (CC0) to any asset credits.
- Copies already published under GPL v3 keep that license.

### 6.2 `// Chapter N:` notes

Wrong or missing in:

- `ErrorHandling.h` (Ch6), `Renderer.h` (Ch12, 29, 39), `Shader.h:3` (Ch10), `EntryPoint.h` (Ch4 and 5)
- `Mesh.h` (Ch34 sphere, Ch43), `Texture.h` (Ch20, 27, 28), `Framebuffer.h` (Ch43)
- `Model.h` (Ch20, 42b), `Material.h` (line 20 is out of date)
- `SceneObject.h` (Ch34, 42b; line 31 should say the ECS is Part XIII, Ch51)
- `Application.h` and `Engine.h` (Ch25), `UIManager.h`, `GLFWManager.h`

Add `Texture3D.h` to the CMake header list. Update the notes for emissive as well.

### 6.3 README, reference and roadmap

- `README.md`: the submodule path is `VizEngine/docs/vis-psyche-docs` (`:23`), the resource path is `build\bin\Debug\resources` (`:105`), and the program must be started from its own folder (`:111`). Add Linux steps. It asks for CMake 3.16 (`:51`), as do `CMakeLists.txt:1`, `02:111` and `03:122`. The book asks for 3.21 at `00:92`, `01:15`, `01:102`, `01:245`, `01:269` and `INDEX.md:129`. Use 3.21 everywhere.
- `A_Reference.md`:
  - `:207`: `instanced.shader` is not a PBR variant. It has simple directional diffuse and specular light.
  - `:307-309`: `PointLight` has Position, Ambient, Diffuse, Specular and the attenuation values, plus `Range` and `GetRange()` from Ch46.
  - `:383`: `ExecuteTransparent(data)` is from Ch43 (`43:303`), not Ch44.
  - `:580-586`: the log and shader error text must match the engine after 4.1.
  - `:714`: exercise 14 cannot work, because `SceneRenderer` does not read `MaterialRef` yet (`:284`). Replace it.
- `ROADMAP.md:374`: `Render()` is missing the `renderer` parameter.
- `ROADMAP.md:150`: Ch49 needs an accessor for the G-buffer material data, and must replace the IBL specular term instead of adding to it. Say that Ch49 introduces both.
- Submodule versions differ. The book uses imgui `v1.92.8` (`16:15`) and tinygltf `v2.9.7` (`18:15`). The engine uses imgui `84b4b359`, a commit before that release, and tinygltf `d8f3bd9`. Move the engine to the book's tags, then build and run again.
- `.gitmodules`: glm comes from `icaven/glm`, while the book uses `g-truc/glm` (`03:90`). Use the book's. tinygltf and the docs use SSH addresses, which fail for anyone without a GitHub key. Use HTTPS.

### 6.4 Git LFS

Done. The two PNG files in LFS were not used any more and are deleted, so a new clone needs no LFS files. Old commits still refer to them. `.gitattributes` still sends new PNG files to LFS, so do not commit new PNG files to the engine repository while the GitHub budget is used up.

---

## Step 7. Real images in every chapter

No chapter contains an image today. Every image added here is a real capture: the Sandbox running, engine debug views, or the tools the reader uses, such as the terminal, the editor and RenderDoc. No drawn image files and no generated pictures.

This step comes after the fixes, because captures taken earlier would show the wrong glass, the mirrored plane and the floating duck.

### 7.1 Delete the old images

Delete all 16 PNG files now in `images/`. No chapter links to them. Do not redraw them. Change `README.md:65` in the book, which describes the folder as "Diagrams and figures".


### 7.2 Flowcharts

Use Mermaid blocks inside the Markdown. GitHub draws them, and changes show up in normal diffs. They are not image files, and they do not count as the chapter's required image.

- Use them for flows, sequences and class relations, such as frame passes, the event path and the start-up order.
- Convert the text flowcharts in Ch0, 4, 7, 23, 29, 30, 32, 39, 42 and 48 where the result is clearer. Check Ch28 as well.
- Keep folder trees, memory layouts and small tables as text.
- Use about 10 boxes at most. Names must match the code at that chapter, with nothing from later chapters.
- Use the default colors, so they work in GitHub's light and dark themes.
- Chapters link images as `../images/NN-name.png`, which GitHub resolves.

### 7.3 Rules for images

- Capture from the reader's build at that chapter, using the replay from Step 0. The current engine shows features the reader does not have yet.
- An image must not show anything from a later chapter. The only exception is the finished scene in Ch0.
- Use one fixed capture size, and compress each PNG. Stay below 900 KB each, in full color: a 256-color palette shows bands. There will be over 100 images, and the book repository does not use LFS.
- Do not edit a capture beyond cropping and placing two captures side by side.
- Fix the camera, window size and object rotation, so that before and after captures line up.
- Name files `NN-short-name.png`, with the chapter number in front. Ch42b uses `42b-`.
- Every image has alt text that describes it, and a sentence in the text that refers to it.
- Captures of the terminal, editor and tools must not show user names, home folder paths or other private details.
- If a picture needs a view the chapter does not teach, use RenderDoc or a temporary change, and say so in the caption. Do not add engine code only for a picture.

### 7.4 Image list

This is the minimum for each chapter. "Sandbox" means the program at that chapter; before Ch23 the drawing code is still in `Application.cpp`.

| Ch | Real captures |
|---|---|
| 0 | Sandbox: finished scene after Ch48 |
| 1 | Terminal: the version checks passing |
| 2 | Program: the triangle |
| 3 | Editor: the folder tree with the submodules. Terminal: CMake configure passing |
| 4 | Terminal: Sandbox starting from the engine library. File browser: both built files |
| 5 | Terminal: colored log output |
| 6 | Program: the empty window. Terminal: OpenGL version in the log |
| 7 | RenderDoc: pipeline stages and vertex input of the Ch2 triangle |
| 8 | Editor: the compiler refusing to copy a class whose copy constructor is deleted |
| 9 | Terminal: buffers created and deleted in the log. The window is still empty. |
| 10 | Sandbox: the quad |
| 11 | Sandbox: textured quad |
| 12 | Sandbox: the result. RenderDoc: the clear and draw calls |
| 13 | Sandbox: the cube, at two rotations |
| 14 | Sandbox: same scene with a narrow and a wide field of view. Change the constructor value for each, and say so. |
| 15 | Sandbox: the scene with several objects |
| 16 | Sandbox: the ImGui panels |
| 17 | Sandbox: before and after lighting, low and high roughness |
| 18 | Editor: the duck's glTF file. Model viewer: the duck |
| 19 | Sandbox: duck without materials |
| 20 | Sandbox: duck with materials, beside the Ch19 capture |
| 21 | Sandbox and log: a key press taking effect |
| 22 | Sandbox: two views reached with the camera controls |
| 23 | Sandbox: window with its panel |
| 24 | Sandbox: the migrated scene |
| 25 | Terminal: key, mouse and resize events in the log. Sandbox: correct picture after a resize |
| 26 | Sandbox: Engine Stats panel, and ImGui taking the input |
| 27 | Sandbox: the scene inside an ImGui panel |
| 28 | Sandbox: nearest and linear filtering, the wrap modes. The chapter does not change the Sandbox, so use a temporary change. |
| 29 | Sandbox: without shadows, with acne, fixed, with PCF, and the shadow map preview |
| 30 | The HDRI file opened in an image viewer. RenderDoc: the six cubemap faces |
| 31 | Sandbox: the skybox from two directions |
| 32 | Sandbox: selected object with its outline. RenderDoc: the stencil buffer |
| 33 | Sandbox: glass pane, with wrong and correct drawing order |
| 34 | Sandbox: normal maps off and on, same view. The normal map texture |
| 35 | Sandbox: the instancing demo. RenderDoc: the single instanced draw call |
| 36 | Sandbox at Ch35: smooth and rough objects under the current lighting, as the starting point for the theory |
| 37 | Sandbox: metallic and roughness range |
| 38 | Sandbox: IBL off and on. RenderDoc: irradiance map, prefiltered levels, BRDF lookup table |
| 39 | Sandbox: each tone mapping operator, three exposures |
| 40 | Sandbox: bloom off and on. RenderDoc: bright areas and blurred result |
| 41 | Sandbox: before and after grading, one capture per control |
| 42 | Sandbox: material variations with their panel |
| 42b | Sandbox: WaterBottle with all maps, and with each map on its own by a temporary change. Emissive factor raised, with bloom. |
| 43 | Sandbox: the scene through `SceneRenderer`. RenderDoc: the list of passes in one frame |
| 44 | Sandbox: the four point lights. RenderDoc: contents of the light buffer. The many small lights arrive in Ch46. |
| 45 | Sandbox or RenderDoc: depth and normals |
| 46 | Sandbox: many small lights, with the light heatmap beside the normal picture |
| 47 | Sandbox: each G-buffer target and the final picture |
| 48 | Sandbox: SSAO off and on, occlusion before and after blur |
| A | Sandbox: finished scene with its panels open |

RenderDoc 1.47 works with the engine under XWayland. The portable build from renderdoc.org is enough. `build/frames.py` in the book repository takes the pictures. Where the list above names RenderDoc but a temporary change shows the same data in full size, the book uses that.

### 7.5 Order of work

1. Delete the old images.
2. Do Ch17, Ch29 and Ch34 first as samples, and get them approved. Include one Mermaid flowchart in Ch29.
3. Write one script that takes the Sandbox captures during the replay, so they can be taken again after later fixes. It adds the capture code to the replayed copy only, never to the repositories. Tool captures are taken by hand.
4. Place the images chapter by chapter.

**Step 7 is done when** every chapter has at least one real capture, no image file is unused, every link works on GitHub, and every Mermaid block draws there.

---

## Step 8. Final check

Result on 2026-12-24, on Linux:

- Every chapter from Ch2 to Ch48 builds, except Ch3, which has no program yet. 788 instructions fit exactly.
- GCC warns only in `glad.c`. Clang builds too, and warns in addition about the unused parameter `count` in `VertexBufferLayout.h`.
- The reader's tree and the engine differ in the order of functions, in names, include paths and some log lines. `SandboxApp.cpp` has the same code. Two pixels of the picture differ.
- All three render paths work with SSAO on and off and with all sizes, without OpenGL errors. Forward and Forward+ are equal except for at most one pixel, and Deferred differs in about 60 pixels.
- 318 of the 334 Khronos files load. The other 16 use compression that the engine does not support, and give an error message. No crashes.
- All links work. Every chapter has an image, and all 13 flowcharts render.
- The controls of point 9 work with real mouse clicks. The scroll wheel also zooms the camera while the cursor is over a panel, as Ch26 says.

The checks were:

1. Replay every Create, Update and Replace block from Ch1 to Ch48 into an empty tree. Build at each chapter boundary.
2. Build the engine with `-Wall -Wextra`. The only warnings should come from `glad.c`.
3. Diff the reader's tree against the engine. Explain or fix each difference.
4. Compare pictures of the book Sandbox and the engine Sandbox after Ch48.
5. Run Forward, Forward+ and Deferred, each with SSAO on and off. Resize to 640x360, 1x1 and 0x0. Expect no OpenGL errors. The pictures should match except for the outline of the selected object.
6. Load the 261 Khronos sample files again. Expect no crashes.
7. Check the links in the book, and search for forward references in each edited chapter.
8. Check that every chapter has an image, every image file is used, and GitHub shows every image and flowchart.
9. Test the interface by hand: normal map checkbox, render path switch, IBL slider, Add Duck, F2 preview.

Not covered: Windows with MSVC, and how GitHub shows the pages.

For each step, change the book and the engine together. Commit the docs submodule first, then the submodule pointer together with the engine change. Commit and push only when asked.

---

## Step 9. Teaching review

A review of every chapter and every picture gave 54 findings. All were handled on 2026-12-24. The code changes, in book and engine:

- Transparent objects are drawn with face culling (Ch33, Ch43). Before, front and back of the glass blended over each other, and a pane with alpha 0.4 covered 64% of the background.
- Color grading uses a real LUT, made in code (Ch41). The neutral LUT changed nothing. `PostProcessPipeline::SetColorGradingLUT()` is new (Ch43).
- **Add Pyramid** and **Add Cube** set normal maps (Ch34). The instancing controls disappear when their object is deleted (Ch35).
- `PBRMaterial` clears the texture slot when a map is removed (Ch42).
- The model loader skips textures that do not have 8 bits per channel (Ch20).
- Removed without use: `SceneRenderer::SetInstancingEnabled()` and `RenderPassData::DefaultLitShader`.

The book downloads the Khronos files at the commit of our submodule. All 15 asset files that the chapters download are byte for byte the files that the engine uses, and the replay tool reports a different version. When you update the submodule, change the commit in Ch11, 15, 18, 34 and 42b too.

---

## Needed from the owner

| What | When |
|---|---|
| Approve the Ch17, Ch29 and Ch34 samples | During Step 7 |

## Parked

Not part of this plan. Do not start without asking.

- **Book site and PDF.** Pandoc is to be replaced later. Astro Starlight is the current candidate, because it can color C++ inside `diff` blocks. Leave `build/` alone until then. Its output will not show the new images or flowcharts correctly.
- **GitHub workflow.** `build-book.yml` has not succeeded since 2026-04-14. The last run did not start, because the account is locked over billing.
