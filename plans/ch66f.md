# Ch 66f: A Tiny Complete Game

Status: done, except that a person has to play both levels (approved 2026-12-27, two chapters: 66f the game, 66g making it feel alive)

## Goal
The reader's MyGame becomes a game: a goal, winning, losing, starting again. It uses only what the engine has after Ch 66e, so it shows what the engine can already do and what is still missing.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Which game | Duck crossing: steer the duck over lanes with moving blocks to the other side | It uses input, behaviours, messages, coroutines, prefabs and scene switching, and needs no physics |
| 2 | Text | The ImGui overlay as it is, named as a limit | The functions exist, and the real game UI comes in Part XVII |
| 3 | Movement | One key press is one hop of one cell (1 m), as a coroutine that grows out of `Hop` | The lanes fit the cells, and every hop is a decision |
| 4 | Size | Two levels, each one a scene file | Shows that a level is data. One value (the tries) must survive a scene switch |
| 5 | Losing | The duck spins through the air in an arc and lands beside the lane (a flat duck was hidden by the car). After a second, the same scene is loaded again | Nothing has to be reset by hand. Tried: the models stay loaded, so it costs nothing |
| 6 | Look | Toy world in a beautiful room, not a plain test scene: real texture sets, composed light. The user judges pictures before the chapter is written | "I do not want a simple utilitarian approach" |
| 7 | Flow | Level 1 at once, help text until the first hop, Escape pauses. After level 2: "You win", the tries, a key to begin again | Clear beginning and end without a title screen |
| 8 | Gaps in the engine | Repair real faults in the chapter that caused them. Missing comfort goes into a list at the end | The chapter shows the engine as it is |
| 9 | Place | Chapter 66f, the last one of Part XIV, before Ch 67. Only MyGame changes | Decided without a question: it needs all of 66 to 66e, and the editor comes next |
| 10 | Who notices a hit | Each `Car` compares its box with the duck in every fixed step and sends the message `Hit`. The duck decides what that means | Decided without a question: physics replaces only the test (Ch 75), the message stays |
| 11 | Cars | One prefab. At the end of its lane, a car comes back on the other side with `SkipSmoothing()`. Nothing is created or removed while playing | Decided without a question: a level file then has only a place and a speed for each car |
| 12 | A key during a hop | It is ignored, and a held key does not hop again | Decided without a question: simple rule, no surprise hop under a car. An exercise can change it |
| 13 | The tries | A `static` variable of the game. It survives a scene switch, but not a new build | Decided without a question: the scene goes, the library stays |
| 14 | The course of a level | One coroutine in a behaviour `Level`: wait for arrival or hit, show the text, load the next scene | Decided without a question: the rules of the game stand in one place, from top to bottom |

## Review
A prototype with two levels ran with the reader's engine of Ch 66e and simulated keys: start, hop, hit, start again, arrive, level 2.
- **The cost named for decision 5 was wrong.** A restart does not load the duck and the cars again. `RemoveUnused()` runs after the new scene has its models.
- **ToyCar** loads. Body, fabric and glass are three meshes, and the game uses only the body. Our renderer ignores its clear coat. One car has 88,837 triangles, so ten cars are nearly 900,000: measure it on the slowest computer that we have.
- **Text from a behaviour** works, because the frame of the UI begins before the update. It is always in the top right corner, and small.
- **The box of a car** has its size in the code or the file by hand. `Bounds` of the mesh has no public test for two boxes.
- **`Level` has to come after `Duck` in the file**, or C++ does not know the type. The chapter needs a sensible order.
- A game that starts anew at each hit must not punish the player with waiting: one second at most.

## Left out
Title screen, sound, score table, lives, animation, real UI text, physics. Each one is named in the list of gaps with the chapter that brings it.

## Work
Engine: nothing, except for real faults.
1. What a game needs, and the plan of this one. `input.json` of MyGame
2. The room: floor, rug, window, sun, books and camera in `level1.scene`. The duck hops by cells
3. The car as a prefab, and lanes
4. `Hit`: the test, the message, the duck in the air
5. `Level`: arriving, text, starting again
6. `level2.scene` (night, lamp, six lanes) without a line of C++, the end, the tries, the pause
7. What was missing: the list of gaps with their chapters

Then: "Check it", limits, pitfalls, two or three exercises that are solved before they go into the book. ROADMAP, INDEX, Ch 0, A_Reference, CLAUDE.md, "What's Next" of Ch 66e and the first page of Part XV.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 66f-level1 | The first level at the start | Player with the reader's MyGame |
| 66f-hop | The duck in the middle of a hop | Simulated keys |
| 66f-hit | The duck in the air and "Ouch!" | Simulated keys |
| 66f-level2 | The second level, only a new file | Simulated keys |
| 66f-win | The end with the number of tries | Simulated keys |

## Look
Tried in the prototype, with the reader's engine and no change to it.
- **Room:** herringbone parquet, a dark red woven rug as the goal, encyclopedias behind it, chess pieces and a baseball beside the lanes. Everything keeps its real size next to the toys. Nothing stands inside a lane.
- **Level 1, late afternoon:** warm sun through a window. The window is a few cubes outside the picture, and only its shadow is visible. Reflections come from the photo of a living room.
- **Level 2, night:** the same room. Blue moonlight through the same window, and an oil lamp with a warm point light. Six lanes instead of four.
- **Duck:** the Khronos duck. The rubber duck of Poly Haven looked orange in this light.
- **Limits to name:** a point light casts no shadow, edges are not smoothed, and all cars are green because the color is in the texture.
- **Time of a frame:** about 2.4 ms in level 1 and 2.7 ms in level 2, at 1280x720 on the development computer. Not measured on a slower one.
- **Downloads:** about 40 MB in total. All of it is CC0 except the duck, which has its own license (see the chapter that introduces it). From Poly Haven, linked and never in the repository: `book_encyclopedia_set_01`, `baseball_01`, `chess_set`, `vintage_oil_lamp`, `herringbone_parquet`, `quatrefoil_jacquard_fabric`, `lythwood_lounge`, `lythwood_room`. From Khronos: `ToyCar.glb`. Readers can use their own files.

## Life
The user: "Looks much better. Think how can we make it more lively." Tried in the prototype, about 90 lines of game code and no change to the engine. Decision: Ch 66g, a chapter of its own.
| What moves | How |
|---|---|
| Duck | Stretches in a hop, squashes on landing, breathes and looks around while it waits |
| Three ducklings | Wait on the rug, look at their mother, jump for joy when it arrives. They give the crossing a reason |
| Fern outside the window | Never in the picture. Only its shadow sways over floor and rug. Behaviour `Sway` |
| Cars | Rattle a little. At night each one has a light on the floor in front of it, a child with a `PointLight` |
| Oil lamp | Its light flickers. Behaviour `Flicker` |
| Camera | Follows the duck softly and shakes at a hit. Behaviour `FollowCamera` |

- **Cost:** a frame of level 2 takes about 5.2 ms instead of 2.7 ms (1280x720, development computer). The causes were not measured one by one.
- **Weak:** the bloom of a headlight on another car is sometimes too strong.
- **Length:** rules and life together are too much for one chapter. Decision: Ch 66f is the game, Ch 66g makes it feel alive.

## To try
- Speeds and gaps: a person must play both levels. A computer can only show that a way exists
- Time of a frame on a slower computer

## Result
- No fault in the engine was found, and no line of it has changed.
- All sets with 1K: about 31 MB. The two prefabs, the garden and the second level are in `files/DuckDuckRun/` of the book.
- Measured (debug build, RTX 5080, 1280x720): Ch 66f 2.5 and 2.9 ms, Ch 66g 4.0 and 4.4 ms. The plant alone costs 1.3 ms, all headlights 0.1 ms.
- The six exercises were solved and tested before they went into the book.

## Name
The user named the game **DuckDuckRun**. MyGame stays the plain project of Ch 55 to 66e. Step 1 of Ch 66f renames folder, project and code file. The user's own copy is in `../DuckDuckRun`.

## Open
Nothing.
