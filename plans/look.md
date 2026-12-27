# Better lighting and assets

Status: in engine and book. Open: the cubes of Ch 62 lie below the sea

## What the user wants (2026-12-27)
The pictures and the assets of the last chapters do not look good. Finish all chapters of 66 first. Then: better lighting, better assets, update the engine, take the pictures of the last few chapters again, and change a little text around them.

## What is wrong with the street, seen in `65-street.png`
- Every lamp has the same strong orange, so walls and ground have one color. The moonlight hardly shows, and there is no cool color against the warm one
- The lamps give no shadows, because only the sun and the moon have a shadow map. Lamps, duck and barrier seem to float
- The ground is bright marble with one material for 40 m. It reflects too much light and has no curb and no road
- The houses are cubes with the fabric of a chair and with wicker, both far too large. No windows, doors or roofs
- The bulbs are flat discs in one color, with almost no glow around them
- Lamps, barrier and switches are plain cubes and spheres
- No anti-aliasing, the edges of the arm and the posts are jagged

## Facts for the grill
- Used by Ch 65, 66, 66b and following. Ch 65 introduces the street, so a new street has to start there
- The chapters download scenes and prefabs from a fixed commit. New files need a new commit and new links in each of these chapters
- Art rule so far: matching texture sets from the Khronos samples, no checker. They have hardly any buildings or street furniture, so another source may be needed. Check the license, and that it is not AI-generated
- Planned later: spot lights and their shadows (80), better sun shadow (81), anti-aliasing (92). Moving one of them forward changes the roadmap
- Checkpoint begins in Ch 73c and needs a road, a booth, a fence and a barrier too

## Answers of the user (2026-12-27)
1. Both scenes, the street and the test scene. All pictures should be beautiful
2. Better assets and values only. No new engine features, so no lamp shadows and no anti-aliasing
3. Look for open source assets. Sponza is allowed as the fallback
4. Pictures from Ch 55 on

## Sources that were checked
| Source | License | Result |
|---|---|---|
| Poly Haven | CC0, files may be shared again. The page for contributors forbids generative AI | **Recommended.** The collection "Hidden Alley" is a realistic street: apartment and factory fronts, street lamps, concrete barriers, hydrant, utility boxes, manhole cover, bench, trash can, roller shutters, fire escape, fence. Also asphalt, pavement and brick materials. As glTF with JPG |
| Sponza of Khronos | CRYENGINE agreement, not a free license | No street. Fallback only |
| New Sponza of Intel | CC BY 4.0 with an added line about use, read it first | 3.7 GB, no street |
| Bistro (ORCA) | CC BY 4.0 according to copies, not checked at NVIDIA | A real street, but about 1 GB |
| Khronos VirtualCity | 3DRT license for tests only | No |

Sizes at 1K textures: street_lamp_01 2.2 MB, modular_urban_apartments_facade 16.5, modular_factory_facade 17.6, concrete_road_barrier_02 2.9, fire_hydrant 5.5, utility_box_01 2.0, water_manhole_cover 2.3, modular_street_seating 7.6, metal_trash_can 5.0, asphalt_02 4.9, concrete_pavement 5.3. About 70 MB together. 2K is about three times as much.

## Pictures from Ch 55 on
128 files for Ch 55 to 66b, and `A-panels.png`. Seen in small size, all of them:
- Terminals, panels alone and lookup tables do not depend on the scene. Panels only change where the list of objects does
- The test scene: the milky glass pane stands in the middle and hides the duck, the brown empty ground behind the table, damask and wicker on a pyramid and a cube, one orange lamp that is too strong
- The street: Ch 65, 66, 66b
- Before and after pairs must still show their effect in the new scene

## To try first
- Load the facade, lamp and barrier with the `Model` class of the engine, and look at one test capture of the street
- A new test scene changes the code or the scene file of an earlier chapter. Up to Ch 58 the scene is made in C++ code, from Ch 59 on it is a file. Find the first chapter to change, and whether Ch 55 to 58 can get a new look without changes before Ch 55

## Trial (2026-12-27)
A street and a test scene with Poly Haven assets load in the engine without warnings. The user saw the captures and decided:

| # | Question | Decision |
|---|---|---|
| 1 | Street | Take the new look and fix the weak spots: dark far end, hard edge of the moon shadow, plain boxes on barrier, posts and curb, fewer house parts for speed. No new engine features |
| 2 | Start of the new look | Ch 56b. The pictures of Ch 55, 55b and 56 stay as they are, and 56b explains the change |
| 3 | Test scene | Stone floor and open sky up to Ch 59, after one more round of work. House fronts behind it from Ch 60 |
| 4 | Assets | Not in the repository, no LFS. The book names each asset with its link, and says that readers can use their own instead |

Smaller decisions, made by Claude:
- 1K textures. The duck in the street stays small, on the concrete block
- The files go to one folder below `VizEngine/assets`, and git ignores it. Scenes, prefabs and materials are small text files and stay in the repository
- Without the assets the engine still runs: a missing mesh is a pink cube and a missing texture is pink, with an error in the log (`Assets.cpp`). The book has to say this
- `*.png` is stored with LFS (`.gitattributes`), so no new PNG files in the engine repository

Values that matter: lamp falloff 1/0/1 with range 7 and diffuse 36/23/12, exposure 1.9, bloom threshold 1.0, moon low and ahead.

## Open
Nothing that needs the user

## Second round (2026-12-27), approved by the user
- The look of the second round goes into engine and book: the street, a stone terrace by the sea for Ch 56b to 59, and houses behind it from Ch 60
- The decoration goes (user): no hydrant, covered car, manhole cover or concrete block. The small duck gets another place, for example on a utility box
- 9 downloads as glTF at 1K, about 60 MB: large_grey_tiles, medieval_red_brick, white_sandstone_bricks_03 (Ch 56b), modular_factory_facade, modular_urban_apartments_facade (Ch 60), cobblestone_floor_04, concrete_pavement, street_lamp_01, utility_box_01 (street)
- Place: `VizEngine/assets/polyhaven/NAME/`, ignored by git. The zip has no top folder

## Order of work
1. Engine: `.gitignore`, materials, prefabs, scenes, and the Sandbox code that names materials. A chapter links to its files in a fixed commit, so each chapter that downloads files (59, 60, 65, 66, 66b) needs a commit with the files in the state of that chapter
2. Book: text from Ch 56b on, new links, all pictures of the scenes, replay
