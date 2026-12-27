# Ch 66b: Messages

Status: ready (the user approved it with the grill of Ch 66 on 2026-12-27: smaller decisions are made without asking)

## Goal
A switch that opens a barrier or turns on a lamp, without knowing which one. The idea to keep: **the sender says what happened, the receiver decides what it means.**

## Decisions
| # | Question | Decision |
|---|---|---|
| 1 | What is a message? | A struct. A class says with `.Receives<&Door::OnActivate>()` what it gets. `Messages::Register<Activate>("Activate")` gives a message without data a name, and a field of type `MessageName` lets the inspector choose one |
| 2 | Delivery of a message | At once, like a call, only to this entity and not to its children. A receiver that could be on, but is still New or Off, is brought to `On` first, with `OnStart` and `OnEnable`. In state Starting it gets the message. `Send()` says how many received it, and gives 0 while the game is stopped or the scene is being cleared. After 32 messages inside of each other: one error, and everything is dropped until the outermost `Send()` returns |
| 3 | Unknown message name in a file | Is kept, does nothing, warning once. The inspector shows it |
| 4 | Sender | Each handler gets the entity that has sent the message as a second parameter, `entt::null` for the engine. A message with a name has no data, so there is no other place for it. Ch 75, 76 and 89 need it |
| 5 | Example | Two posts with the same class `Switch`: one opens the barrier of Ch 66, the other one turns a lamp on and off. The key moves from `Barrier` to `Switch` |
| 6 | `Lamp` | Keeps `IsOn` as a registered field. A message changes `IsOn`, not `Enabled`, because a behaviour that is off gets no messages. `OnDisable()` makes the lamp dark, `OnEnable()` shows `IsOn` again |
| 7 | When does `Send()` start nobody? | While behaviours are being ended: scene cleared, entity removed, prefab updated. Otherwise a behaviour that has just ended would start again, and never get `OnDestroy()` |
| 8 | `Send()` from a system or the application | Allowed. While a handler runs, removals wait, as in Ch 66. Afterwards `Send()` does not remove them itself, because a system can be in a loop. The next phase does it |
| 9 | Where is "stopped" known? | In `Scene`, because `Messages` does not know the runtime |
| 10 | Switched off in this frame, but still in state On | Gets no message. `Send()` looks at `Enabled` and `IsActive()` of each receiver |
| 11 | A handler throws | The counter for the depth goes back, also then |
| 12 | Light on the post of a switch | Shows that the camera is near enough. It cannot show the state of the target, because the switch does not know it |

The user made decision 1, against the recommendation (types without names), and the example in 5. The rest came without asking.

## Review
1. A limit of the depth alone is not enough: with two messages per handler, the calls double with each level. Measured: 16.7 million calls at a depth of 24. So after the first error, everything is dropped.
2. `SendMessage` is a macro of Windows. So the function is `Messages::Send()`.
3. Switching off the head of a lamp would make the head invisible. The prefab gets a dark head and, around it, a glowing one with the light.
4. The materials of a prefab are shared, so a switch cannot glow by changing its color: both posts would. It switches a small child entity on.
5. `MessageName` is a new type in `FieldValue`. The program does not compile until files and inspector both know it.
6. Functions that receive a message have to be public.

7. The numbers 7 to 12 come from a fresh agent (2026-12-27), by reading the code of Ch 66. Each one needs a test.
8. `Barrier` keeps the field `Range`, although the switch now has one too. Ch 66c needs it again, and the files stay valid. If it would be without any use in this chapter, remove it from class and prefab here, and add it again in 66c: decide while building.

## Left out
Messages to all children, messages with data from the inspector. Triggers: Ch 75.

## Work
`Core/Messages.h/.cpp`, `Receives()` in `ComponentRegistry`, `ComponentFile.cpp`, `Inspector.cpp`, tests. `Behaviour`: a message brings its receiver to `On`. Sandbox: `Switch`, `Lamp`. Assets: `switch.prefab`, `street_lamp.prefab`, `street.scene`.

Steps of the chapter:
1. The barrier with a key of its own: why the second object with a key is a problem
2. A message as a struct, `Receives()`, and `Send()`
3. The switch opens the barrier
4. Names for messages, and a field that chooses one
5. The lamp uses the same switch
6. Circles, receivers that are off, unknown names
7. Tests

Roadmap: row 66b, note for 75 (triggers). Class lists in `A_Reference.md`.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 66b-lamp-on / 66b-lamp-off | The same lamp before and after the switch | `capture.py`, pair |
| 66b-switch | The selected switch with Target and Message | `capture.py` |
| 66b-open | The barrier opened by the switch, post in the picture | `capture.py` |

## To try
- Range of a switch: large enough for the flying camera, and never both posts at once

## Results
Engine done on 2026-12-27. Chapter, pictures, `shots/ch66b.py` and roadmap are open.

- 203 tests pass, 23 of them new, in Debug, Release, and with AddressSanitizer and UBSan. The only leak report has 183 bytes, all inside the NVIDIA driver, as in Ch 66.
- No new warnings with `-Wall -Wextra -Wpedantic` (GCC for everything, Clang for the changed engine files, without building).
- Bit-identical to the version before, in Forward, Forward+ and Deferred: the test scene (frame 30), and the street with all ten lamps on, with the two new posts removed for the comparison (frame 60). So the dark head inside the glowing one is never seen while the lamp is on.
- 41 switches between the two scenes with AddressSanitizer and UBSan, each time in the street with messages, copies of barrier, switches and lamps, a reload of all three prefab files and `Remove()`: no errors.
- The street, loaded and saved again, is the same file, except for the angle of the turning duck.
- One `Send()`: 25 ns in Release, 33 ns by name, 3 ns for a direct call. In Debug 1.1, 1.2 and 0.18 microseconds. 10000 receivers with one component each.
- I removed or changed 24 single lines of the engine, one after the other. Each time a test fails or hangs, for two of them only after I had made a test stricter. Without the rule that everything is dropped after the first error, the test with two sends per function does not come to an end.

To try, settled:
- The range is 4 m, measured from the foot of the post to the camera. From the usual height of 1.7 m that is 3.6 m on the ground. The posts are 9.8 m apart, so never both at once. From the start camera (9.6 m), F does nothing.
- "Barrier Switch" at (2.7, 0, 2.4), next to the post of the barrier. "Lamp Switch" at (-2.9, 0, 10.4), behind the barrier, for Left Lamp 3.

Decided while building:
- `Range` is gone from `Barrier` and `barrier.prefab` (Review 8). It would be a slider without effect. A file that still has it can be loaded, the value is ignored.
- `Messages::Send(scene, receiver, message, sender)`. `Send()` is no function of `Behaviour`, so each call says who sends.
- "Stopped" is now only in `Scene`. `SceneRuntime::SetRunning()` and `IsRunning()` forward to it, so there are not two values that can differ.
- Decisions 2 and 7 together: while the scene is being cleared, `Send()` gives 0 for everybody. When a single entity or behaviour ends, or a prefab changes, receivers that are on still get messages from `OnDisable()` and `OnDestroy()`, but nobody starts. So an enemy can tell a counter that it is gone. The rule is in `Behaviour::End()` and not in the three callers, because `RemoveBehaviour()` and the inspector do not go through `EndBehaviours()`.
- An unknown name is in the log once, from `Messages::Find()`, when a file is read or when somebody sends it.
- `Switch` works in `OnFixedUpdate()`, as the barrier did, so F does nothing in a pause.
- `Lamp` also has an `OnUpdate()`, so that the checkbox `IsOn` in the inspector works. `OnEnable()` is still needed, or the light comes one frame late.
- In `street_lamp.prefab`, the old "Head" is now called "Glow" and keeps its ID. The new "Head" is the dark one.

Limits for the text:
- Two messages need two function names, because `&Door::OnMessage` with two versions has no clear address. `Send()` counts functions: a class that receives the same message with two of them counts twice.
- A receiver that is New or Off while another behaviour ends does not get the message, and nobody sends it later.
- A circle is stopped, not undone: the first 32 calls have happened.
- A lamp or barrier that is saved with `Enabled` off still shines after loading. It has never started, so `OnDisable()` does not run (from reading the code, not tried). The light of a switch is `Disabled` in its prefab and does not have this problem.
- Two switches in range at the same time both send.

Not tested: Windows and MSVC, a real key press and a gamepad (the capture feeds the key F into `InputActions`), choosing a message by a click in the list.

## Open
Nothing.
