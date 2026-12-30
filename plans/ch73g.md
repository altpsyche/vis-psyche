# Ch 73g: Dune Permit Begins

The game was called Checkpoint until 2026-12-30. Older plans still use that name.

Status: done

## Goal
The reader starts the game Dune Permit with nothing but the finished download of Ch 73f: a project made in the editor, playable with boxes, three visitors, one decision each, one consequence.

## Facts (checked 2026-12-30)
- No object can be without a shadow, so "the shadow disappears" is not possible yet. Possible today without a change in the engine: show and hide (`SetEnabled`), move and scale, exchange a material, the hour of the sky (`Atmosphere::Hour`).
- Text exists only through ImGui (`UIManager`). Real text comes in Ch 85.
- There is no ray against objects (Ch 76). Whether the player looks at a thing can be calculated from the angle between the camera and the direction to it.
- The roadmap has decided: the game is in this repository, in its own folder, not part of the main build, and built only against the installed package.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Puzzle | The stamp makes it true. Compare paper and visitor. If a wrong paper is approved, the world changes to fit the paper, and stays so | User |
| 2 | Movement | The player stands behind the desk and looks around with the mouse. Walking comes with Ch 77 | User |
| 3 | Visitors | Ilse: red coat, one suitcase, true. Otto: "arrived at night", false at noon, and his stamp makes it night. Vera: "the sun is shining", false at night, and her stamp brings the sun back | User. One decision reaches the next visitor |
| 4 | End | A report without a score: who was approved, and how the world is now. A key starts another day | User |
| 5 | Stamp | Two stamps on the desk. Look at one, it lights up, click. By the angle to the camera, without a ray | User |
| 6 | Look | Every model is made by an artist and credited: Kenney (CC0) and single models from Poly Pizza (CC0 and CC BY 3.0). No shapes of our own, except for ground and road. Colors of version A | User, 2026-12-30. Replaces the composed boxes |
| 7 | Next day | The world stays as it is. At night, Otto is right and Vera is wrong, so the second day is another puzzle | User |
| 8 | Teaching | Steps in our editor with pictures. The finished scene and prefabs are a download too, for comparing | User |
| 9 | Place | A repository of its own, `/home/siva/dev/DunePermit`, like DuckDuckRun. Nothing of the game is in the engine repository. The book links to files of the game by commit | User, 2026-12-30. Replaces the folder in this repository. The roadmap must say so |
| 10 | Tool | Only the package that Ch 73f has made. No engine code changes in this chapter | Roadmap. This is the test of the release |
| 11 | Real faults of the engine | Repaired in the chapter that caused them, then the package is made again. Missing comfort goes into a list at the end of the chapter | Same rule as for Ch 66f |
| 12 | Where the story is | One coroutine in one behaviour, `Day`. The visitors and stamps are only data and messages | Same as `Level` in Ch 66f: the rules stand in one place |

## Code (three behaviours, one message)
- `Visitor`: `Lines` (a list of texts, the paper), `Claim` (a choice: nothing about the world, it is night, the sun is shining).
- `Stamp`: `Approves`, `Reach` (the angle), `Glow` (an entity that is shown while the player looks at it). Sends `Stamped`.
- `Day`: `Visitors` (a list of entities), places for the queue, the window and both ways out, seconds for the change of the light. Calls one visitor after another, shows the paper, waits for the stamp, changes the hour, shows the report.
- `Head` for the camera: the mouse turns it within limits. The body does not move.

## Review
- **`Vera` is only interesting after `Otto`.** Who denies Otto sees no wonder on the first day. The report has to give a hint, for example "It was a day like every other", so that people try another stamp.
- **The hour runs from noon to midnight over some seconds**, and not at once: that is the moment of the game. The sky light follows in parts over several frames (Ch 58d), so the end has to be watched for a visible delay.
- **Midnight is hour 0 or 24.** The way back from night to noon goes on through the morning and does not run backwards.
- **"Low sun" and "noon" at once** works only with a small `NoonHeight`. To try: 20 to 30 degrees.
- **At night, the red coat must still be visible**, or Ilse cannot be judged on the second day. The lamp in the booth has no shadow (only the sun has one), so its light goes through walls. To name as a limit, Ch 80 changes it.
- **The paper is an overlay in the upper right corner.** `SetNextWindowPlace()` counts from the corner of the whole window, not from the panel of the game, so in the editor a paper with it would lie over other panels. A gap for the list, found before the start. `StartOverlay()` is right in both.
- **The mouse is captured, and Escape lets it go**, as in the street. The click that takes it back must not stamp.
- **The angle works only because nothing stands between player and stamp.** From Ch 76 on, a ray does it.
- **A new build in the middle of a day** begins the day again (Ch 66c). The hour is in the scene and survives.
- **`Stop` in the editor brings the noon back**, because play mode restores the scene (Ch 71f). That is right, but has to be said.
- **Exported game**: the hour is not saved after quitting. Saved games are Ch 91.
- **Replay**: `DunePermit/` starts from the files of the template, with the names filled in. The tool learns this step, so that the book does not print them again. Its tree must be compared with the engine too.

## Left out
Walking (77), real text and a paper on the desk that can be read (85, 86), sound (87), saved games (91), more visitors, a rule that changes. A menu.

## Work
Engine: nothing, except for real faults.
New: `DunePermit/` with project file, `src/Dune Permit.cpp`, `input.json`, one scene, prefabs `visitor`, `booth`, `stamp`, materials.
Book tools: a step for a new project from a template, downloads from `DunePermit/`.
Steps: 1 unpack the release and make the project, 2 the booth in the editor, 3 looking around, 4 a visitor as a prefab, 5 paper and stamps, 6 the day as one coroutine, 7 the world follows the paper, 8 report and next day, 9 export, 10 what we missed.
The chapter ends with the list of what was missing. Publishing 0.1 is a separate decision of the user, after the open points of Ch 73f.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 73g-booth | The booth in the editor while it is built | Editor of the package |
| 73g-visitor | The prefab and its fields in the inspector | Editor of the package |
| 73g-day, 73g-night | The same view before and after the wrong stamp | Exported game |
| 73g-report | The report at night | Exported game |

## To try
- Composition: two or three versions of light and colors. The user chooses.
- Can somebody who has not read the text understand what to do? Someone else plays it for five minutes.
- Length: if the chapter gets longer than about 1500 lines, the booth and the first stamp become 73g, and the day 73h.

## Results (2026-12-30)
- Look: version A. The project has its scene, 20 materials and the prefabs `visitor`, `stamp`, `booth`, `fence`, `fence_lamp`, `stone_gate`. Otto and Vera are copies of the one visitor with another size, other materials and a hat below.
- Played with the real mouse in the exported game: all approved, all denied, night kept until the second day. Escape lets the mouse go, and the click that takes it back does not stamp.
- (With the box version:) Works in the play mode of the editor, and as an export for Windows in Wine (start and first visitor only).
- Fault found: with all three approved the sun sets and comes back, and the report said "a day like every other", because it compared morning and evening. `Day` now remembers that something has changed.
- The glow of the stamps was too bright and became white. Emission is about 1 now.

### What we missed (for the end of the chapter)
- Real text on the paper and in the report (85, 86).
- A window at a place in the game's panel: `SetNextWindowPlace()` counts from the whole window of the editor.
- A ray against objects (76), a switch for the shadow of one object, shadows of lamps (80).
- The editor warns about four unknown components when a project opens for the first time, because its game is not built yet.

### Models (2026-12-30, decided)
Kenney: Blocky Characters (the version with a glTF without a skeleton), Nature Kit, Furniture Kit, Building Kit, Graveyard Kit. Poly Pizza: stamp, two hats, clipboard, folder, suitcase, desk lamp. List with links and licenses in `assets/CREDITS.md` of the game. The export copies it into `LICENSES.txt`, and the game shows the credits while C is held.
The Kenney files came from a mirror on GitHub, because kenney.nl refused the automatic download. Compare them with the originals before the game is published.

### Fault of the engine, found with these models
The export follows the files that a `.gltf` names, but not those of a `.glb`. The newer packs of Kenney are `.glb` files with a `colormap.png` next to them, so an exported game has no texture there (an error in the log). Same for changed files, and for new names after a move (Chapters 72c, 72d, 73c). **Repaired** in Chapter 72d (names in the text part of a `.glb`), with tests in 72d and 72e. The workaround "always" is gone from the project, and the exported picture is the same to the pixel.

### Chapter (2026-12-30)
- The scene is cut into prefabs that the reader downloads (`desert`, `booth`, `night_lights`, `clipboard`, `suitcase`, hats, `stamp`, `visitor`), without any component of the game. The reader adds the components, the copies and the values in the editor.
- The code grows in five steps, and each one was built without warnings and played.
- Found while writing: with 7 degrees for each stamp, both light up between them, and one click uses both. Now 6.5, with 13.08 degrees between them. `Day` without a `Sky` crashed at Otto, now it does nothing.
- Done by hand in the editor: new project, dropping prefabs, adding `Stamp`, choosing `Glow`, **Apply to** the prefab, five materials at once, play mode, Shift+F1. The other values were written by a script.
- Checked: all denied, all approved, Otto approved and Vera denied, second day, editor, Linux export, Windows export with the draft package in Wine.
- `replay.py` makes the project from the template, and compares the code with `../DunePermit`.
- The game is at github.com/altpsyche/DunePermit. The first commit has only `assets/`, for the download of Step 2. The second is the finished game. Both links of the chapter name a commit.

## Open
- Real Windows, the reader for three chapters, and the playtest of DuckDuckRun are still needed before 0.1 is published.
