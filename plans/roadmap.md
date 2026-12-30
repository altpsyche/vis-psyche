# Roadmap direction

Status: done, written into `ROADMAP.md` on 2026-12-27. Where the two differ, `ROADMAP.md` is right

## Goal
Decide where the book, the engine and the game are heading, then bring `ROADMAP.md` in line with it.

## Decisions
| # | Question | Decision | Why |
|---|----------|----------|-----|
| 1 | Which goal wins: book, usable engine, game, modern graphics? | All of them | None is dropped, so conflicts are settled by order: each goal gets a milestone at which it is finished |
| 2 | Order of the milestones | Engine, game, Vulkan. Exact releases: decision 8 | Modern graphics stays last |
| 3 | Who uses the engine, in which language | C++ users with a prebuilt engine: editor, engine library, player. A game is assets, scenes and a small C++ library | Works without building the engine. Scripting may come later on top of behaviours |
| 4 | Export | A chapter at the end of the editor, before physics | Follows from 2 and 3: release 0.1 must be able to give away a project |
| 5 | Platforms of engine, book and releases | Windows and Linux | User changed this after the first review: not Linux only. The user has no Windows computer, and CI does not work yet, they will fix it |
| 6 | What comes before the first game | Physics, text, game UI and audio (Ch 74-77, 85-87) come before it | It should be more than a prototype |
| 7 | Gizmos | Ch 71b: move handle by hand (ray, closest point on an axis, dragging), then ImGuizmo takes over with move, rotate, scale, local and world, snapping | Teaching first, then a library. ImGuizmo: MIT, active, draws through ImGui, so Vulkan needs nothing extra |
| 8 | Releases | 0.1: editor preview after the editor chapters and export, street scene as example project, no game. 0.5: playable Checkpoint after Ch 78, without final text, sound and skinned visitors. 1.0: Checkpoint, the only game. 2.0: Vulkan next to OpenGL | Solves the conflict between 2 and 6 |
| 9 | Movement in Checkpoint | The player walks in one booth and one yard | Uses character controller, triggers, doors and 3D sound |
| 10 | Visitors, and what Checkpoint covers | As much as possible: skinned people, and a visible use for every engine system. Read as: more features, still 5-10 minutes | The game proves the engine. All of Phase 5 is needed before it |
| 11 | Target of the port | Vulkan, written by us, without NVRHI. OpenGL stays. D3D12 only as short comparisons | User changed this after the review: more to learn, nothing is lost, and Vulkan runs on both platforms |
| 12 | Theory chapters 95-100 | Two small programs in raw Vulkan: a triangle, then a textured cube | The reader knows raw Vulkan before our layer hides it |
| 13 | Chapters to cut | None. If a chapter is merged or moved, each of its topics gets a named new place | User: features must not be skipped, and moved ones are followed up |
| 14 | Start of Checkpoint | Right after 0.1: a short chapter makes the project and a rough level. Each later system chapter ends by using its feature there | The game shapes the systems, not the other way round |
| 15 | Sandbox | Stays as test program. Its files move to `Sandbox/assets` in the export chapter. Old chapters stay as they are | An installed engine contains only its own files |
| 16 | Shader language of the port | Stay in GLSL, compiled offline to SPIR-V. HLSL only as a comparison | Vulkan does not need HLSL |
| 17 | Content of 73c | Playable grey-box: three visitors, a document as ImGui text, approve or deny, one consequence. The puzzle gets a grill of its own before | Shows early whether the game works |
| 18 | People in Checkpoint | Free CC0 character packs, the whole game in their simple style. Check each license before use | Files may be in a public repository |
| 19 | How both APIs stay | A thin layer of our own, shaped like Vulkan, with two backends. Each pass is written once. First all passes move to the layer on OpenGL, then the Vulkan backend follows. VMA and volk as helpers | Pictures can be compared at each step, no pass is written twice |

## Review
- Decision 6 against 2: with physics, UI and audio in milestone 1, the first release is not right after the editor, and little is left for milestone 2. Solved by 8.
- D3D12 runs only on Windows. Vulkan runs on both, so 11 holds with the new decision 5.
- Ch 95-100 are six chapters of theory without code. Each chapter should be a state of the engine that compiles (`CLAUDE.md`). Solved by 12. By 13, their topics need a list of where each one goes.
- Ch 78 (Physics Debugging) has no use in the game, and Ch 74 already draws the shapes. It stays by 13, with profiling and common errors as its content.
- Numbers: only Ch 42 (83 and 93) and Ch 65b (66) name planned chapters. New chapters before them get a letter (68b, 71b, 73b, 73c), so these stay true. After Ch 94, the numbers are new.
- Moving the Sandbox files (73b): change `Sandbox.vizproject`, `.gitmodules` (`gltf-samples` is a submodule of 1.4 GB), `replay.py:70`, `terminal.py:509` and the engine's `README.md`. Asset IDs stay the same. The engine's own files in `VizEngine/src/resources` do not move, because Ch 30 downloads the HDR file from `raw/main`.
- A prebuilt engine has to ship headers too: its public headers include GLM, EnTT and spdlog. It needs install rules and a CMake package, and none exist. This goes into Ch 68b, right after New Project, which then uses the package. Today's `VizEngine` is already a shared library.
- A release built on a new Linux needs that system's C++ library or a newer one. The export chapter has to name the oldest supported system.
- Editing in the editor consists of clicks, which `replay.py` cannot do. As in Ch 65, the reader also gets the finished scene file as a download, and the tool uses that.
- The table in the roadmap gives "Deep understanding of modern graphics APIs" as the learning goal. That covers only the last phase, so it no longer fits decision 1.
- The Vulkan programs of Ch 95 and 96 stand next to the engine. The engine itself does not change there, but the repository still compiles.
- With Vulkan only, the shaders do not have to become HLSL. Solved by 16.

### Review by a fresh agent (2026-12-27)

Its main claims were checked in the code.

**What release 0.1 still needs**

| Problem | Where it is solved |
|---------|--------------------|
| `VizEngine.h` includes `EntryPoint.h`, which defines `main()`. A game library would contain one | 66: only programs include it |
| ImGui is inside `libVizEngine.so` and exports nothing, so an editor program cannot call it. A second copy would have its own context | 67: export ImGui, or put the UI of the editor into the engine library. ImGuizmo goes to the same side |
| `vizpsyche_add_project` writes the engine's resource folder as an absolute path into the source tree | 68b, with relative paths, which were planned for 94 |
| Install rules, CMake package, headers of the dependencies, a test project built against the installed copy | 68b Installed Engine (new) |
| Export has to follow scene, prefab, material and texture, because the street refers into 1.4 GB of samples. Assets that only C++ names need a list in the project file | 73b |
| The street scene uses `Spin`, a component of the Sandbox | 73b: the example project gets its own game library |
| Licenses: Duck (SCEA), damask and marble (CC BY 4.0) | 73b: replace the Duck, add a file with notices |
| The library built here needs glibc 2.43 | 73b: build releases in a container with the oldest supported system |
| `CMakeLists.txt` says version 1.0.0 | 73b: 0.1.0 |

**Tools of the book**, before the chapters that need them: pictures of the editor and the player (`capture.py`, before 67), `cmake --install` (`replay.py`, before 68b), moving folders with `mv` (73b), downloads of models and sounds from this repository, which are read as text today (73c).

**Size**: the step in Checkpoint at the end of each system chapter is short and of fixed size.

**Notes that move**: captured cursor 88 to 77. Handles and `SmoothMotion` 71 to 71b. New for 71b: a drag reports its start and end, for undo in 73. ImGuizmo has open issues in docked windows (#317, #327), so 71b sets its draw list and rectangle itself.

**Stale text in `ROADMAP.md`** besides the rows: Graphics API, libraries table, pedagogical approach, phases, "Why Last?", deliverable of Phase 7, "Dedicated modern API theory", macOS and ray tracing under Future.

**Check of 0.1**: another C++ user tries it on a clean computer.

## Use of each system in Checkpoint
| Ch | Use |
|----|-----|
| 74, 75 | Objects on the desk fall and collide, triggers at the gate |
| 76 | Pointing at objects |
| 77 | Walking |
| 78 | Finding the errors of the level, no visible use |
| 79 | From the menu to the game with a loading picture |
| 80 | Desk lamp, searchlight |
| 81 | The road outside the fence, longer than the 30 m box of today |
| 82 | Barrier, doors, stamp |
| 83 | Fence and crates as instances |
| 83b | Scanner |
| 84 | Visitors |
| 85, 86 | Papers, menus, prompts |
| 87 | Voices, stamp, ambience |

### Windows without a Windows computer (level 1 tried in Ch 68)
| Level | How | Finds |
|-------|-----|-------|
| 1 | On this computer: `clang-cl` with the Microsoft headers and libraries from `xwin`, started with Wine. Works since Ch 68, all tests pass | Most compile and link errors, missing exports, paths, start and rendering |
| 2 | CI, when the user has fixed it: MSVC on Windows and GCC on Linux, tests without a window. The engine repository has no workflow yet, only the book has one | What only MSVC reports |
| 3 | A person with a Windows computer, before each release | Real drivers, installation, window behaviour |

A chapter is done when level 1 passes. A release needs level 2 and 3. Until then, the text says what was not tested.

### Second review by a fresh agent (2026-12-27)

It looked at Windows and at the layer with two backends. The findings are in the "still need" lists of `ROADMAP.md`. The main ones:

- Unloading a game library can crash, because EnTT makes storages in the library that touches them first (66).
- The claim about `glClipControl` was half wrong. It must be `GL_LOWER_LEFT`, not `GL_UPPER_LEFT` (98).
- RGB formats and D24S8 are not usable in Vulkan on many GPUs (98).
- One GLSL source needs macros and rules for bindings (97), and a compiler in the editor (99).
- The chapters that move the passes were too long. Phase 7 now has 17 chapters, 95-111.
- A release for Windows must be built with MSVC. `clang-cl` gives other EnTT type IDs and says little about MSVC.

## Where the old chapters 95-110 went
| Old | Now |
|-----|-----|
| 95 GPU Architecture | 95, async compute in 111 |
| 96 Vulkan Concepts | 95 |
| 97 D3D12 Concepts | 97, as a comparison |
| 98 Memory Management | 96, residency in 105 |
| 99 Synchronization | 95, 96, 108, hazards of a frame in 110 |
| 100 Pipeline State | 95, 96, root signatures in 97 |
| 101 NVRHI Architecture | 97, without NVRHI |
| 102 Device and Swapchain | 104 |
| 103 Porting Buffers and Textures | 98, 105 |
| 104 Shader Compilation | 99, HLSL, DXC and DXIL as a comparison |
| 105 Shader Permutations | 100 |
| 106 Porting Pipelines | 98, 106 |
| 107 Porting the UI | 103, 107 |
| 108 Porting the Passes | 101, 102, 103, 108, 109 |
| 109, 110 Render Graph | 110, 111 |

## Set without a question
- In 2.0, the raw OpenGL classes work only when the program starts with OpenGL. Games made with 1.0 start that way.
- Checkpoint lives in this repository in its own folder, but is not part of the main CMake build. It is built only against the installed package, so it tests what a user of the engine gets. `replay.py` can already build projects outside the main tree, such as MyGame.
- Ch 77 makes the player walk. Ch 88 then covers how it feels: head height, steps, sprinting.
- The player is generic: a game has no `main()`. It comes with the game library in Ch 66.
- The order inside Phase 5 stays.

## Left out
- Scripting, macOS, D3D12 backend (a third backend of our layer): after 2.0, in "Future Considerations".

## Work
`ROADMAP.md`: direction table, milestones, phases, rows 66, 67, 68, 68b, 71, 71b, 73b, 73c, 77, 88, 94-111, notes, book structure, total, decisions, future.

## Open
- Models for the people and the props of Checkpoint, with a license that allows a release (Ch 73f)

## Review of the editor phase (2026-12-28)
A review by a fresh agent (Fable) found that the plan was strong on the inside of the engine and thin on what a user touches every minute. The user accepted all of this. The details are in `ROADMAP.md`, Phase 4.

| # | Decision |
|---|----------|
| 20 | 16 chapters instead of 11: 67 Views, 67b Editor Program, 67c Scene Documents, 68 Installed Engine, 68b Projects, 68c Play Mode, 69 Hierarchy, 70 Inspector, 70b Undo, 71 Viewport Tools, 71b Gizmos, 72 Asset Browser, 72b Materials and New Assets, 73 Project Settings, 73b Export, 73c Checkpoint Begins |
| 21 | Play mode, reload, automatic saving and the clipboard use the scene as JSON text, not a copied registry |
| 22 | The engine exports ImGui, the editor is a program of its own |
| 23 | An exception in the game stops play mode, not the editor. For real crashes there is automatic saving |
| 24 | Picking reads entity IDs from a texture |
| 25 | A plain material editor in 72b, and 83b replaces its inside |
| 26 | Release with debug information is the default for editor and template |
| 27 | 0.1 is made after 73b, and published when 73c has been built with it |
| 28 | New order after Ch 68 (2026-12-28, user): 69 Hierarchy, 69b Changes in Copies, 70 Inspector, 70b Undo, 71 Viewport Tools, 71b Gizmos, 71c Play Mode (was 68c), 72 Asset Browser, 72b Materials and New Assets, 72c Creating and Opening Projects (was 68b), 73 Project Settings, 73b, 73c. First edit, then play, then assets, then projects. Older plans still use the old numbers. Decision 29 changes 69b |
| 29 | Ch 69 is two chapters (2026-12-28, user): 69 Scene Hierarchy, 69b Editing Entities. Changes in Copies is 69c |
| 30 | Viewport tools are five chapters (2026-12-29, user): 71 Selecting in the Viewport, 71b Viewport Helpers, 71c Hiding and Locking (with statistics), 71d Gizmos, 71e Play Mode |
