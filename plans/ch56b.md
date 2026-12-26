# Ch 56b: Shared Materials

Status: done

## Goal

Materials are assets like meshes. Many objects share one, a change reaches all of them, and a material can live in a file of its own that is saved from the panel. Color textures are decoded exactly, by the GPU.

## Decisions

| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Whose material is it? | `MeshRenderer` holds a `std::shared_ptr<Material>`. A change affects all objects that use it. "Make Unique" gives one object a copy | Closes the gap in the roadmap, allows sorting by material (Ch 93) |
| 2 | Material files | Load and save. `assets/materials/wicker.material`, short JSON with factors and the IDs of the textures | A unique material gets its ID by being saved. Ch 59 needs IDs for all materials |
| 3 | sRGB | Color textures become `GL_SRGB8_ALPHA8`. The slot in the material decides: base color and emissive are color, the rest is data | Exact filtering and mipmaps. Later it would change a loading interface with more users |
| 4 | Orientation of images | The rule of glTF for all: `Assets` never flips, and our four shapes turn V around | Any material fits any mesh |

Decided without a question:

| Topic | Decision |
|---|---|
| Name in the component | `Surface` stays, so the code changes from `Surface.X` to `Surface->X` and nothing else |
| No material | `Surface` has the default `std::make_shared<Material>()`, so it is never `nullptr` by itself. `Scene::Add()` does not change, and the passes need no check |
| API | `Assets::GetMaterial(id)`, `Assets::SaveMaterial(material, path)`, `FindID(material)`. ID of a glTF material: `#material/N` |
| Reading a file | As the settings (Ch 55b): each value is checked, a missing one keeps its default, a wrong one gives a warning. The functions in `Settings.cpp` are private and know no decimal numbers, colors or texts, so `Material` needs its own |
| Fields of a file | All of `Material`: colors, factors, `AO`, emissive, alpha mode, cutoff, double-sided, five textures |
| Missing or broken file | A pink material of its own for each missing ID, logged once. An empty pointer would hide the object and lose the ID |
| Mesh without a material in a glTF file | Gets a default material of its model, as one more entry at the end of its list. The static one would be shared by all models |
| Users of a model | Meshes, textures and materials. `RemoveUnused()` repeats until nothing is left to free, because a material lets go of its textures only then |
| Save | A material with a file overwrites it. A new one is called after the object, with a number if the name exists. One from a glTF file cannot be saved, the panel says "Make Unique first" |
| Presets | Give the object a new material. Before, they replaced the values, which would now change every object with that material |
| V of the shapes | A helper after `ComputeTangents()`: `v = 1 - v`. The tangents were computed before, so normal maps keep their direction |
| `Texture(path)` | Keeps the flip and no sRGB, for the chapters before. `Assets` uses a new way to load. A comment warns: in a color slot, such a texture is now too bright |
| Color and data | Part of the lookup, not of the ID, also for the textures inside a model. An image in both kinds of slot is loaded twice: 3 of the sample models do that |
| Missing texture | Pink in every slot, as in Ch 56. In a data slot the light is wrong, but the reference survives "Save". An empty slot would delete it from the file |

## Review

| Finding | Consequence |
|---|---|
| `Enable Normal Maps` empties the slot of the four materials. "Save" would then write a material without its normal map | The Sandbox keeps the four maps while they are off, and the panel hides "Save" for that time |
| `unlit.shader` does not decode its texture today. With an sRGB texture it gets linear values, which is right, since the tone mapping encodes again | Check in a picture. The Sandbox does not use it |
| `gbuffer.shader` encodes the albedo with `pow(1/2.2)` again, and `deferred_lighting.shader` decodes it | Stays. It saves bits in the G-buffer and has nothing to do with the texture |
| The exact sRGB curve differs from `pow(2.2)` in dark colors, not only after filtering | The picture changes slightly near the camera too. The chapter shows a difference picture and says which part comes from what |
| `replay.py` links only `gltf-samples`, so files in `VizEngine/assets/materials/` stay in the copy | Nothing to change. Try it once with a `.material` file |
| Computed: against `pow(2.2)`, the exact curve gives up to 8.5 of 255 more in the darkest colors, about 1.5 less in the middle | Expected size of the difference |
| The ground is the only user of marble and sets the roughness to 0.3. Damask and gold drop their occlusion map | The files contain that, or the picture changes for a reason that nobody names |
| Glass, lamp and other materials made in C++ have no file | Two more files. Note for Ch 59: a material without an ID goes into the scene file |
| The copy of a scene for play mode (Ch 67) copies pointers. A material that is changed while playing stays changed | Same as Unity. Note for Ch 67 |
| `Assets::GetTexture()` of Ch 56 flips, here it stops | One changed line, together with the shapes, or the picture is upside down in between |

Review by the Fable model on 2026-12-26: pass after fixes. The fixes are in the tables above. Nothing was built or drawn for it.

## Left out

- Own values per object on top of a shared material
- Tiling, other texture transforms
- Editing or sharing the shader of a material (Ch 83)
- Undo (Ch 73), renaming (Ch 72)

## Work

Engine: `Components.h`, `Scene`, `Model`, all passes that read `Surface` (Forward, Deferred, `DepthNormalPrepass`, `ShadowPass`, outline in `SceneRenderer`), `Texture`, `Mesh.cpp`, `Assets`, `defaultlit.shader`, `gbuffer.shader`.

Project: six files in `VizEngine/assets/materials/`: marble, damask, wicker, gold, glass, lamp. `LoadTextureSet()` disappears.

Sandbox: line with ID and number of users, "Make Unique", "Save", presets.

Tests: write and read every field of a material without textures, wrong values, missing fields.

## Images

| Name | Shows | How it is taken |
|---|---|---|
| 56b-shared, 56b-unique | Two cubes, one slider, before and after "Make Unique" | `capture.py`, pair |
| 56b-pow, 56b-srgb | Far part of the ground with `pow` and with sRGB, enlarged | `capture.py`, pair |
| 56b-orientation | `wicker.material` on a glTF model and on the cube | `capture.py` |
| 56b-panel | Panel with ID, users and buttons | `capture.py` |

## To try

| Experiment | Decides |
|---|---|
| Turned V against flipped image, without sRGB | Must be equal. Mipmaps of images with odd sizes may differ by 1 of 255 |
| sRGB against `pow`: near, far, strong contrast | Whether the picture pair shows it, and which texture shows it best |
| Only the material of the duck on a cube, delete the ducks, Remove Unused | The model must stay |
| Rename a texture file, start, save its material | The path must still be in the file |
| `glGenerateMipmap()` on sRGB textures | Must average in linear space on this driver |

## Results

Engine code, tested on Linux (RTX 5080) on 2026-12-26.

- **Orientation alone** (new code, but still with `pow`) against Ch 56, 12 pictures in three paths plus two more: about 1 % of the pixels differ, scattered one by one, by at most 6 to 10 of 255 from the start position. With the camera just above the ground, up to 36 in single highlights. All images there have sizes that are powers of two, so the mipmaps are not the reason. It looks like rounding in the texture filter, which now walks through the image in the other direction. No pattern moved.
- **sRGB** against `pow`, start position: 1 of 255 in a third of the pixels, 3 or more in 1.5 %. The average brightness is the same. The large differences (up to 101) are all in one place: the thin gold threads on the black damask of the pyramid. The old way averaged encoded values, so bright lines next to black came out too dark. **Best pair for the chapter: the pyramid, not the ground.** The ground differs by at most 43, in single pixels.
- `glGenerateMipmap()` averages in linear space on this driver: black and white give 188, and 127 without sRGB. Alpha is averaged as it is.
- Lifetimes in all three paths: ducks deleted and Remove Unused, the model goes. Only its material on the cube, the model stays (1 user). A unique copy of that material on the cube, it stays too, because of the texture. A material file goes together with its textures in one call.
- Ten models with up to 83 materials: every material and texture ID leads to its object and back.
- Missing and broken files: pink, logged once. A file with wrong values gives one warning each. A missing texture keeps its ID when the material is saved.
- Real clicks on Make Unique, Save, Preset, Enable Normal Maps and Remove Unused, done by a test hook in a copy of `UIManager`: all as planned. While normal maps are off, there is no Save.
- Stress run (1x1, 0x0, 240x180, 4K, path switches, comparison): no OpenGL error, only the known performance warning.
- 28 test cases, 157 assertions pass. GCC debug, Clang release: no new warnings.

Different from the plan:

- `RemoveUnused()` does not repeat. Materials go first, and nothing else in `Assets` uses something from `Assets`, so one pass is enough.
- V is turned inside `ComputeTangents()`, after the tangents: one line instead of a helper with four calls.
- Every model has the material for meshes without one, always as the last entry, so `GetMaterialForMesh()` needs no special case.
- The code for the file is in `Core/MaterialFile.h/.cpp`, not in `Material`.
- The JSON type uses `float`, so 0.6 is written as 0.6 and not as 0.6000000238418579.
- Enable Normal Maps now works for all materials, also for the bottle. Before, only for the four texture sets.
- The panel counts objects with the same material, not pointers.
- The hand-written files contain only what differs from the defaults. Save writes all values, and each number of a list in its own line.
- `GetTextures()` and `GetTexture()` of Ch 56 have one more parameter, `TextureUse`.

Limits for the chapter: Save on a pink material writes a pink file, also over a broken one that somebody could still repair. A texture asked for with the wrong use from inside a model is pink. Save in the panel does not ask before it overwrites.

Chapter text, 2026-12-26: `replay.py` applies every instruction and the result builds. Pictures differ from the table above: the bottle on a cube (Ch 56 and 56b) shows the orientation, two ducks instead of two cubes, and a list of the assets. The difference of sRGB is small in the picture, and the chapter says so.

Not checked: Windows and MSVC, `unlit.shader` with an sRGB texture (the Sandbox does not use it), a very long run.

## Open

Nothing.
