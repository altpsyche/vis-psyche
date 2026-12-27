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

## Open
Nothing.
