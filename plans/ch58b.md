# Ch 58b: Environment

Status: done (approved and built 2026-12-26)

## Goal

The sky and the light that comes from it belong to the scene. They are a component on an entity, so the inspector shows them, `Duplicate()` copies them, and Ch 59 saves them.

The one idea to keep: what makes a scene look the way it does belongs to the scene, not to the program that shows it.

## Decisions

| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Where do sky and IBL settings go? | Into a component, before Scene Files | Decided in the grill of Ch 59 |
| 2 | Post-processing in the scene too? | Yes, all of it, as a second component: exposure, tone mapping, bloom, color grading | As the volumes of Unity and Unreal. Recommendation was exposure only |
| 3 | Setters of `SceneRenderer` for sky, IBL maps and intensity, ground, clear color | Removed. The scene is the only source. `SetUseIBL()` and `SetShowSkybox()` stay as switches for experiments | Same step as for the lights in Ch 52 |
| 4 | Bloom is also a quality setting (Ch 55b) | Both must want it: the scene says how it looks, the user can only switch it off | Quality limits what the scene asks for |
| 5 | Second sky | No photo. User: "Let's make a lovely sky system. It'll be a refreshing visual chapter after a while" | Own chapters, see `plans/sky.md` |

Decided without a question:

| Topic | Decision |
|---|---|
| Sky | New asset type: `Assets::GetSky(id)`, ID is the path of the HDR file. Holds cubemap, irradiance map and prefiltered map. Loaded once, freed by `RemoveUnused()`, never written after loading. The class can be built from any cubemap, a file is only one source |
| BRDF table | Does not depend on the sky. `SceneRenderer` makes it once |
| Field type | `std::shared_ptr<Sky>` joins `FieldValue`. The compiler names the places that miss it |
| No sky / missing file | Empty text: `GetSky("")` gives `nullptr`, so background color and no IBL. Missing file: pink sky with its ID, the rule of Ch 56. It is also in the list of broken files in the panel. Skies are not watched, so `GetBrokenFiles()` takes them from a set of its own |
| Several environments | One entity decides the whole look: the first active one with an `Environment`. `PostProcessing` is read only from that entity. EnTT visits the newest first, so a copy takes over from its original. A line in the log when more than one is active |
| Components | `Environment { SkyPtr, IBLIntensity, GroundColor, GroundIntensity, Background }` and `PostProcessing { Exposure, ToneMapping, WhitePoint, bloom threshold, knee, intensity and passes, color grading switch, LUT contribution, saturation, contrast, brightness }`. In the Sandbox both are on one entity "Environment". The member is `SkyPtr`, as `MeshPtr`: `std::shared_ptr<Sky> Sky` does not compile with GCC. The registered name is "Sky" |
| Default values | Those of `SceneRenderer`, `PostProcessPipeline` and the Sandbox today, so the picture stays the same |
| Gamma | Stays in the renderer: it belongs to the display, not to the scene |
| Color table (LUT) | Stays with the program, which makes it in C++. It has no ID. The scene has only its contribution |
| Tone mapping curve | An `int` with names: `.Choice("ToneMapping", &PostProcessing::ToneMapping, { "Reinhard", ... })`. A list in the inspector, the name in the file. No new type in `FieldValue`, and the next enum gets it for free. A number without a name is written as a number. The reader takes a known name or a number, and warns about any other name |
| Scene without the components | Black background, no IBL, default post-processing |
| `Skybox` | Owned by `SceneRenderer`. `Render()` gets the cubemap as an argument, so it keeps no sky in memory and compiles its shader once |
| `PostProcessPipeline` | `Process()` takes a `const PostProcessing&`. The setters, getters and members for these values go, or they would do nothing without a message. The bloom switch, gamma and the LUT stay |
| Bloom | Runs if the switch of the user is on and the intensity is above 0. Without the second check, the passes would run for nothing. The number of blur passes is limited to 1 to 10 where the renderer reads it |
| Colors | `.Color("GroundColor", ...)`: a hint like `Degrees`, so the inspector shows a color picker. Also for the lights |
| Blending several environments | No |

## Review

| Finding | Consequence |
|---|---|
| A pink sky must exist without a file, and `EquirectangularToCubemap()` accepts any 2D texture | One pink pixel goes through the normal way: cubemap, irradiance, prefiltered. No special case |
| The pink sky also lights the objects, except the instanced ones, which have no IBL until Ch 83 | Wanted. Nobody can miss it |
| The quality settings write the bloom switch | The component never touches it. `UsesGraphics()` stays right |
| `PBRMaterial` keeps the old IBL textures in all three paths: its setters ignore null, and `SetupLighting()` sets them only with IBL. It holds the textures, not the `Sky`, so `Assets::GetList()` shows 0 users while the memory stays full | The setters accept null, and `SetupLighting()` always calls them. Test with `weak_ptr` or GPU memory, not with the list |
| Loading takes about 75 ms: 43 for the file, 4 for the cubemap, 24 for IBL (CPU times from the log, RTX 5080) | One stutter when somebody types a new path. Limit, Ch 79 |
| Without a sky, ground color and IBL intensity do nothing: the shader uses them only with IBL. An environment without a sky is a weak example | The second environment has the same HDR file with another intensity, ground color, exposure and color grading. "No sky" is an experiment for the reader. The new sky is Ch 58c |
| Ch 58c draws the sun disk in the sky shader, so `Skybox` changes again. A computed sky must not write into an asset, or `dusk.hdr` would change for everybody and Ch 59 would save the wrong path | The grill of 58c decides who owns a computed sky |
| The panels ask `m_UseIBL`, but IBL also needs a sky: SSR debug view, prepass text, SSR text | `SceneRenderer::IsUsingIBL()` says what the last frame used. The panels ask that |
| Enter in an empty field gives `GetSky("")` | `nullptr`. For materials the same input gives a pink one today, that stays |
| The second environment is newer, so it would win at the start | It starts disabled |
| Between the steps 2 and 3, the component is visible but has no effect | The chapter says so |

Reviewed by a second agent on 2026-12-26: 14 findings, all in this table or in the decisions.

## Left out

- Hot reload of sky files, blending, volumes with a place in the world
- Computed sky (58c), time of day (58d), clouds (next to Ch 92)

## Work

Engine: new `Renderer/Sky.h/.cpp`. Changed: `Components.h`, `ComponentRegistry` (`Choice`, `Color`, `Sky` field, two registrations), `ComponentFile`, `Inspector`, `Assets` (`GetSky`, `FindID`, list, broken files, `RemoveUnused`, `Clear`), `Skybox`, `SceneRenderer`, `PostProcessPipeline`, `PBRMaterial`, `ForwardRenderPath`, `CMakeLists.txt`, `VizEngine.h`.

Sandbox: sky and IBL code in `OnCreate()` goes, entity "Environment" comes. The sections Skybox, IBL, HDR and Post-Processing keep only the switches for experiments, gamma and the texts. "Clear Color" leaves "Scene Controls".

Steps: 1. `Sky` as an asset. 2. `Environment` component and the new field type, `Color`. 3. The renderer reads it, setters go. 4. `Choice`. 5. `PostProcessing`. 6. Two environments, one switch.

Tests: both components to JSON and back without a sky, a name that is no choice, a number without a name, `GetSky("")`.

Roadmap: new rows 58b, 58c and 58d, two for clouds next to 92, the total and the book structure. "Atmosphere" leaves row 92. Also `INDEX.md`, `chapters.yaml`, `CLAUDE.md`, and `A_Reference.md`, which says that the Sandbox owns the `Skybox`.

## Images

| Name | Shows | How it is taken |
|---|---|---|
| 58b-inspector | Entity "Environment" with both components | `chapter-images` |
| 58b-dusk, 58b-overcast | Two environments with the same sky, switched with `Active` | Pair from one run |
| 58b-missing | Pink sky after a wrong path | `chapter-images` |

## To try

| Experiment | Decides |
|---|---|
| Start picture against Ch 58 in all three paths | Must be equal in every pixel |
| Change the sky 20 times, then no sky, then `RemoveUnused()` | GPU memory goes back |
| Color picker for lights, whose values go up to 100 | Needs the HDR flag of ImGui. If it changes values above 1, the lights keep their number fields |
| No environment, 1x1 window, comparison on | No crash, no OpenGL error |

## Results (2026-12-26, engine half built)

| Experiment | Result |
|---|---|
| Start picture against Ch 58 | Equal in every pixel: three paths, with and without instanced cubes, comparison |
| 20 skies, then none, then `RemoveUnused()` | GPU memory 2098, 2821, 2100 MB, so about 36 MB per sky. 0 of 60 textures alive |
| Color picker for lights | The square of the picker limits the brightness to 1 (`imgui_widgets.cpp`, `ColorPicker4`). The lights keep their number fields, `Color` is only for the environment |
| No sky, no environment, missing sky, `ToneMapping` 9 and -3, 1000000 and -5 blur passes | No crash, no OpenGL error. A number without a curve gives the picture without tone mapping |
| 1x1, 240x180, 3840x2160, each also with comparison | No crash, no OpenGL error |
| Entity "Environment" to JSON and back | Same picture |
| First second environment ("cold") | Bad: contrast 1.2 made the cube and the pyramid black, and it was not cold. Color grading has no tint, and the only LUT is warm. Now "Overcast Environment": exposure 0.6, saturation 0.3, contrast 0.9, IBL 0.6 |

Changed against the plan: the skybox shader may be missing, then `SceneRenderer` logs it and draws no sky. The warning about several environments says which one is used.

With the old null checks in `PBRMaterial`, 2 textures (18 MB) of the last sky stay in memory.

Not tested: Windows, resizing a visible window by hand, clicking the inspector widgets (seen in the captures only).

## Open

Nothing.
