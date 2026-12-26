# Ch 63b: Fixed Time Step

Status: engine and chapter done, not committed

## Goal
Code that adds up small steps, such as a falling ball, gives the same result at every frame rate, and still moves smoothly on every screen. The idea to keep: **a simulation has its own rhythm, and the picture shows a moment between two of its steps.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Who smooths the motion? | The engine, for any entity with a component. `UpdateWorldTransforms()` draws a blend, `Transform` stays the truth | Physics (Ch 74) and the character (Ch 77) need it. Children and cameras below follow |
| 2 | Debug lines from a fixed step | Kept until the next step | No flicker, visible in a pause, Ch 74 can draw contacts |
| 3 | Demo | "Drop Balls": one ball per frame, one in fixed steps, and a slider for slow frames. Not saved | They drift apart in front of the reader. The default scene and older pictures stay |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| 4 | Hook | `Application::OnFixedUpdate(float step)`, 0 to many times per frame, after the input and before `OnUpdate()` |
| 5 | Rate | `GameClock::StepTime`, a constant like `MaxFrameTime`. Changed while building: a setting in `EngineConfig` would have made the constant of Ch 63 useless, and nobody needs it yet |
| 6 | Who counts | `GameClock` collects game time. `TakeStep()` is true as long as a whole step is left, `GetStepFraction()` is the rest |
| 7 | Component | `SmoothMotion` with the last two results and a flag that says if they are valid. Registered without fields, so the inspector adds and removes it and a scene file keeps it |
| 8 | Recording | `Scene::BeginStep()` and `EndStep()`, called by the application around its fixed systems. Ch 65 takes them over. `BeginStep()` sets the flag. While it is not set, nothing is blended. `SetParent()` clears it, and so does `Scene::SkipSmoothing(entity)` for a teleport |
| 9 | World transforms | `UpdateWorldTransforms(float stepFraction = 1.0f)`. 1 is the newest state, so old calls and tests stay. Position, rotation and scale are blended separately. `WorldTransform::Local` stores the blend |
| 10 | Overlay | Its own CPU stage "Fixed steps" |
| 11 | Order in a frame | Input, clock, `UIManager::BeginFrame()`, steps, `OnUpdate()`. So `WantsKeyboard()` is current in a step |
| 12 | Exact place in the world | `Scene::ComputeWorldMatrix()` becomes public |

## Review
Calculated without the engine:

| Frames per second | Height of bounces 1 to 6 from 3 m, each keeps 0.8 of the speed |
|---|---|
| 20 | 1.85, 1.04, 0.57, 0.26, 0.12, 0.04 |
| 60 | 1.87, 1.18, 0.70, 0.42, 0.26, 0.15 |
| 144 | 1.91, 1.20, 0.76, 0.48, 0.30, 0.19 |
| 1000 | 1.92, 1.23, 0.78, 0.50, 0.32, 0.20 |

| Frames, time scale | Frames without a step |
|---|---|
| 60, 1 | Depends on the screen: 0 to 0.3%, and up to about 25% if both rhythms are nearly equal |
| 144, 1 | 58% |
| 60, 0.1 | 90% |

Simulated: speed is changed first, then the height, and the ball is clamped to the ground. The other order gives 0.73 instead of 0.42 at 60 FPS, so the chapter shows this code.

Points 16 to 22 come from a fresh agent, which also tried the blend with the real `Scene`.

1. **Fixed steps are equal, not exact.** 60 steps give 0.42 for the 4th bounce, the best value is about 0.50. At 144 FPS the ball per frame is nearer to it. The chapter must not promise a correct result.
2. **At 60 FPS both balls end up at nearly the same heights,** but the smoothed one is up to one step behind: 0.13 m during the first fall. Without the slider for slow frames the demo proves nothing.
3. **Angles cannot be mixed.** Tested with 200,000 random rotations that turn by 0.1 rad and are read back with `FromMatrix()`: mixing angles gives a completely wrong rotation in the worst case, because the same rotation can have other angles. `slerp` between quaternions stays between the two (largest difference 0.0997). Ch 74 will write such angles. `glm::quat(vec3)` has another order of rotations than our `Transform` (0.71 rad apart in one example), so the quaternion comes from the matrix of `GetModelMatrix()`.
4. **Moving an object by hand.** The blend would pull it back, and in a pause it would never arrive. So a field is blended only while it is still what the last step wrote. Otherwise the picture takes it from `Transform`.
5. **One owner per field.** If `OnUpdate()` moves an object that a step moves too, point 4 switches the smoothing of the position off. Turning it is fine: see 16.
6. **`WorldTransform` is now the picture.** Up to one step (17 ms) behind `Transform`. Drawing, culling, lights and cameras want exactly that. `ComputeWorldMatrix()` still uses the truth.
7. **No spiral.** Expensive steps make long frames, which ask for more steps. The limit of Ch 63 stops it: at most 6 steps per frame, 30 at a scale of 5. Then the game gets slower.
8. **Input.** `IsKeyPressed()`, `IsKeyReleased()`, `GetMouseDelta()` and `GetScrollDelta()` hold for one whole frame, so a step can miss them or count them twice. Rule: read them in `OnUpdate()`. Held keys are fine. Leads to Ch 64.
9. **One step in a pause** (F9) adds exactly one step to the rest, so exactly one step runs. The amount becomes the length of a fixed step.
10. **Debug lines need no change in `DebugLinePass`.** Lines from a step go to a second list. It is emptied before each step, and copied into the normal list once per frame after the steps. Lines of a deleted object or an old scene stay until the next step. `Run()` does not empty it: the first step does, after one or two frames.
11. **Lines and picture differ** by up to one step, because lines show the exact state.
12. **Capture tool.** 1/60 s per frame gives exactly one step in each of 10 million frames, tested. Two changes are needed: see 19 and 20.
13. **Fast rotation.** More than half a turn per step is drawn the wrong way round. A limit.
14. **Spin and Hover stay in `OnUpdate()`.** They give the same result at any frame rate. `Blink` does not, because it drops the rest of its interval: a good counterexample. The chapter says when a fixed step is needed, and when not.
15. **Not "deterministic".** Other compilers and other moments of input give small differences.

16. **First version: one test for the whole `Transform`.** A character that walks in steps and turns with the mouse in each frame would have lost its smoothing: 0 to 83 mm per frame instead of 35. So each field is tested alone.
17. **Changes inside a step were drawn as a sweep.** An object created at 50 was drawn at 25, a teleport from 101 to 0 at 50.5, and a new parent put it at 151 instead of 101. The flag in 7 and 8 fixes it.
18. **An object that comes to rest.** `UpdateWorldTransforms()` skips what has not changed. If it compared the exact `Transform`, the object would stop at its last blend. It compares the blend instead. If both results of a field are equal, the value is taken as it is, because `glm::mix(p, p, t)` is not always `p`, and resting objects would be calculated again in each frame.
19. **The capture tool searches for `UpdateWorldTransforms()` without an argument.** It would find nothing and draw every change of a shot one frame late, without an error. It must find the call with its argument and repeat it.
20. **The capture tool always saves frame 5** (0.08 s). The balls need a frame number and a time step per shot.
21. **Steps must not read `WorldTransform`.** It belongs to the picture and depends on the frame rate. `ComputeWorldMatrix()` gives the exact place. The other way round, code in `OnUpdate()` that follows a smoothed object reads `WorldTransform`, or it trembles.
22. **Slow frames end at 80 ms.** With VSync at 60 Hz such a frame can already take 100 ms, which is the limit. Beyond it, both balls run in slow motion.

No hacks. Balls and slow frames are tools for the experiment.

## Left out
- More exact ways to add up motion: one sentence. Jolt does it in Ch 74
- Collisions: the ball knows only the height of the ground
- Smoothing of values other than a `Transform`

## Work
Engine:
- `GameClock`: steps and fraction. The single step of Ch 63 (F9) is already as long as a fixed step
- `Application::OnFixedUpdate()`, loop and CPU stage in `Engine::Run()`
- `Components.h`: `SmoothMotion`, registered. `Scene`: `BeginStep()`, `EndStep()`, `SkipSmoothing()`, `SetParent()`, blend in `UpdateWorldTransforms()`
- `DebugDraw`: list of the step
- Sandbox: `Bounce` (registered), "Drop Balls" (replaces the old balls, `Transient`), "Slow Frames", smoothing on and off, stage in the overlay
- Tests: number of steps, fraction, pause, one step, blend, one field moved by hand, parent and child, created, moved and given a parent inside a step, coming to rest, lines of a step
- Book tools: `build/chapters.yaml`, `build/shots/ch63b.py`, `capture.py` and `Shot` (points 19 and 20). Then retake one old picture as a check

Chapter: two balls that disagree; collecting time; the loop; the stutter in slow motion; two results and a blend; quaternions, only stated; moved by hand; debug lines; when to use which.

Roadmap and reference: row 63b; note for 64 (single presses and steps); 65 (takes over `BeginStep()`, `EndStep()` and `OnFixedUpdate()`); 66 (behaviours need a fixed update); 71 (dragging works through point 4); 74 (bodies write `Transform` in the step and get `SmoothMotion`, a step reads `ComputeWorldMatrix()` and not `WorldTransform`, lines from a step are solved); 87 (sound must know pause and scale).

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 63b-balls-fast, 63b-balls-slow | Both balls at nearly the same height, and apart with slow frames | Same game time, 60 and 12 FPS. Near the top of a bounce (1.5 s), where one step of delay is about 1 cm |
| 63b-stutter, 63b-smooth | One mark per frame in slow motion, each a little to the side: stairs, and a smooth curve | Marks as debug lines, by a temporary change |
| 63b-panel | The controls and the stage in the overlay | Panel |

## Results
Linux, RTX 5080, debug build unless noted.

- Without balls: 0 bytes different from the engine of Ch 63 in all three paths, frames 5 and 60.
- Heights of the first bounces above the ground, in meters, in the running engine:

| Frames per second | Red, per frame | Green, fixed steps |
|---|---|---|
| 12 | 1.53, 0.83, 0.34 | 1.87, 1.18, 0.70 |
| 20 | 1.85, 1.05, 0.58 | 1.88, 1.18, 0.71 |
| 60 | 1.88, 1.18, 0.71 | 1.88, 1.18, 0.71 |
| 1000 | 1.92, 1.23 | the same path as at 60 |

  At 12, the small differences of green come from reading once per frame. Its real path is the same.
- Largest distance between the balls: 0.96 m at 12 FPS, 0.31 at 20, 0.13 at 60, where the green one is one step behind. With "Slow Frames" at 80 ms in real time: 0.67 m.
- Time scale 0.1 at 60 FPS: without smoothing 90% of the frames show no motion, and then the ball jumps up to 106 mm. With smoothing 3%, and at most 11 mm.
- Pause: 0 bytes different after 10 frames, with the arrow of the last step still there. F9 moves on.
- `UpdateWorldTransforms()` with 10,000 entities, release build: 0.155 ms before, 0.18 ms now, 2.2 ms if all of them have `SmoothMotion`, turn and move.
- 139 tests pass, 9 of them new. No new warnings, no OpenGL errors, odd sizes with falling balls.
- The balls had to go to z = -3. At -7 they fell out of the picture of the default camera.
- Not tested: Windows, real clicks, a real 144 Hz screen, saving while balls fall.

## To try
- Done: slow frames make the distance clear
- Marks: can you see the difference without help?
- Scale 0.1 in the running program: does the smoothed ball glide?

## Open
Nothing.
