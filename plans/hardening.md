# Hardening before Chapter 67

Status: done, except for the two postponed points below

Three independent reviews on 2026-12-27 looked at the pedagogy of the book, at the sync of book and engine, and at the architecture and the repository.

## The goal of the user
A real engine to build games with, and a book that is fully aligned with it. The engine repository contains only what the engine needs. Knowledge should be transferable, not the assets.

## Decisions of the user (2026-12-27)
| # | Question | Decision |
|---|---|---|
| 1 | Tests | Stay in the engine repository. They prove that it works |
| 2 | Sandbox, scenes, prefabs, materials | Out of `VizEngine/` into `Sandbox/` now. A repository of their own at Ch 73b, when the example game appears |
| 3 | Order | This hardening, then a chapter with a tiny complete game in MyGame, then Ch 67 |
| 4 | Three render paths | Decided before the next lighting feature (Ch 80), with measurements |

## Work
| # | Step | State |
|---|---|---|
| 1 | Automatic checks on GitHub: build and tests with GCC, Clang and MSVC, and the replay of the book | written, all Linux steps work in a clean clone. It cannot run yet: GitHub starts no job, because the account is locked over billing |
| 2 | Clean repository: configure loads only the libraries, demo content goes to `Sandbox/`, no submodule with all Khronos samples. README, the old `PLAN.md` and two tracked `imgui.ini` files are gone too, and the sky image is a download from Poly Haven | done |
| 3 | The 31 older files (Ch 4 to 42) with different code become identical in book and engine. No difference was a fault of the book, so the engine took the version of the book, and no early chapter changed its code. `replay.py --compare` demands it from now on, also on GitHub | done |
| 4 | The book builds like bricks: no chapter names, promises or prepares something that a later one brings. Placeholders for Forward+ and Deferred moved from Ch 43 to 45, 46 and 47, `Roughness` from Ch 15 to 17, and about 80 sentences in Ch 2 to 47 changed. `build/forward.py` in the book demands it from now on, also on GitHub | done |
| 5 | Versions of scene files: a chapter that changes a scene or prefab shows the change as a diff. A whole file is downloaded only when it is new, and twice for `sandbox.scene` (Ch 59, 60), where the reader makes the change in the program and our file is only an offer | done |
| 6 | Book: the introduction says what the engine can do and what is missing, who the book is for, and lists all chapters. Part XIV has three groups in the index, the introduction and the roadmap. The 33 chapters from 42b on that end with limits have two or three exercises each, made from these limits. The diffs in Ch 30, 32 and 33 fit in only one place. | done |
| 7 | Book: Ch 9, 10, 13, 14, 17, 19, 21 and 23 have a background, reasons next to the code and a "Check it", with seven new pictures. The code did not change. The checks that change the code were run in the program of the reader, with simulated input for keys, wheel and flying | done |
| 7b | Proof of what nobody had tried. All 67 exercises were solved and run on Linux: 22 had a wrong or misleading text, and are corrected. The engine compiles for Windows with Clang and passes its tests in Wine, after two repairs. HTML, EPUB and PDF of the book are built and repaired. Not proven: MSVC, a real Windows, and the checks on GitHub (step 1) | done |
| 8 | A tiny complete game in MyGame, as Ch 66f (the rules) and Ch 66g (life). See `plans/ch66f.md` | written, the user has not played it yet |

## Postponed by the user (2026-12-28)
Neither blocks Ch 67. Both must be done before release 0.1 (Ch 73b).
- [ ] **Checks on GitHub** (step 1): the user unlocks the billing of the GitHub account. Then start `check.yml` again (`gh workflow run check.yml`) and repair what it finds. Until then, MSVC and a real Windows are not proven
- [ ] **DuckDuckRun** (step 8): the user plays it. What they notice goes into Ch 66f and 66g, or into the roadmap

## For Ch 67 and later
The first four points are in the roadmap of the book now, at Ch 67, 68b and 97. The decision about the render paths is there too, before Ch 80.
- A small public header for games. Today `VizEngine.h` includes nearly the whole engine
- `SceneRenderer` is made for one window. The editor needs several views, each with camera, target and history
- 35 direct OpenGL calls are outside of `OpenGL/`. No new ones, and the old ones move before Vulkan
- `VP_GAME_BUILD` demands exactly the same compiler version. That does not fit an engine that is installed ready to use (Ch 68b)
- Anti-aliasing (Ch 92) could come earlier. Volumetric clouds (Ch 92c) could wait until after 1.0

## Parked, from the old plan for Chapters 0 to 48
- **Book site and PDF.** Pandoc is to be replaced later. Astro Starlight is the current candidate, because it can color C++ inside `diff` blocks. Until then, `build/build.py` only gets repairs. Done: notes, links between chapters, diagrams, numbers of headings, lists directly after a line of text
- All links to the Khronos samples (Ch 11, 15, 18, 34, 42b, 42c) name the same commit. `replay.py` reports a link that does not
