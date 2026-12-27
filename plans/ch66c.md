# Ch 66c: Timers and Coroutines

Status: ready (the user approved it on 2026-12-27: smaller decisions are made without asking)

## Goal
A behaviour that tells a story over time: open, wait 3 seconds, wait until nobody is in the way, close. First with a timer, then with a coroutine. The idea to keep: **a coroutine is a function that can stop in the middle and go on in a later frame.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Behaviour is switched off while it waits | Its timers and coroutines stand still, and go on when it is on again | User. One rule: who is off does nothing |
| 2 | Timers and coroutines? | Both. `After(seconds, function)` and `Every(seconds, function)` first, then `Run(Task)` | User took both in Ch 66 |

Decided without asking:

| # | Topic | Decision |
|---|---|---|
| 3 | What can a coroutine wait for? | `co_await Seconds{ 3.0f }`, `NextFrame{}`, `NextStep{}` (the next fixed step), `Until{ condition }`, and another `Task` |
| 4 | Which time? | Game time, with the time scale. In a pause, `Seconds` and timers stand still. `NextFrame` and `Until` go on, as `OnUpdate(0)` does |
| 5 | When do they go on? | `NextStep` directly before `OnFixedUpdate()`, all others directly before `OnUpdate()` of the same behaviour. Never at another place. `Run()` only notes the task, it starts at the next such point. The runtime also visits a class without `OnUpdate()`, if something waits. The barrier is such a class |
| 6 | Who owns them? | The behaviour. When it ends, waiting ones are destroyed, after `OnDisable()` and before `OnDestroy()`. A copy has none, as with the other state of the engine |
| 7 | Stop one | `After()`, `Every()` and `Run()` give a number, and `Stop(number)` ends it. `StopAll()` ends all. What runs at the moment only gets a mark, and goes after it has returned. That also counts for a coroutine that is stopped by a message further down the call stack, and for the function of a timer |
| 8 | Removing while a coroutine runs | It counts as a function of the behaviour, so the rule of Ch 66 for removing applies |
| 9 | Exceptions | Go up through waiting tasks to the outermost one, and from there out of the behaviour as in Ch 66 |
| 10 | Saving, copying, prefab changes | Waiting is not saved. The rule of Ch 66 helps: `OnStart()` looks at `IsOpen`, and starts the closing again if the barrier is open |
| 11 | Example | The barrier: message, arm up, 3 seconds, `Until` the camera is out of the way, arm down. A second message while it waits begins the 3 seconds again. The signal light blinks with `Every()` while the arm moves. A small local object ends the blinking, so it also ends if the task is stopped. That shows why local objects of a stopped coroutine are destroyed |
| 12 | Where is the code? | `Core/Task.h` with `Task` and the things to wait for. The list of waiting ones is a member of `Behaviour` |

## Review
Tested in a prototype of about 60 lines with GCC 16 and Clang, `-O0` and `-O2`, AddressSanitizer and UBSan:
1. Waiting for another `Task` works with symmetric transfer. Local objects of a coroutine that is destroyed while it waits are destroyed, also when an inner task waits.
2. Exceptions go from an inner to an outer task, and can be caught there.
3. A coroutine can start another one with `Run()` while the runtime goes through the list, if the elements do not move and new ones wait for the next pass.
4. **A lambda with captures as a coroutine** loses its captures as soon as the lambda is gone. Parameters by reference are just as dangerous. The chapter teaches: member functions, parameters by value. Pitfall table.
5. `Task` is `[[nodiscard]]`: a call without `Run()` or `co_await` does nothing at all.
6. `Every()` keeps the rest of the time, so that it does not get slower with each frame. At most one call per frame, so a very short interval cannot block the program.
7. `Yield` is a macro of Windows, so no function has this name.
8. For 66d and 66e: a waiting coroutine and the function of a timer point into the game library. They go with their behaviour.
9. A coroutine allocates memory once per call. Fine for stories, bad for thousands of calls per frame. Measure and name it.

10. Tested by a fresh agent: with GCC, symmetric transfer uses the stack in Debug. 60000 tasks that finish at once, awaited in one loop, worked, and 100000 crashed. Named as a limit.
11. An empty `std::deque` takes 80 bytes and 576 more on the heap with GCC. The list of waiting things is a pointer that is created at the first use, so a behaviour without a story pays 8 bytes.
12. Tests for: a class with only `OnStart()`, stopping through a chain of messages, `StopAll()` inside a timer, removal in the middle, off and on again, prefab reload, `Duplicate()`.

## Left out
Saving a waiting story (Ch 91), waiting for a message, tasks outside of behaviours, results from a `Task`.

## Work
`Core/Task.h`, `Behaviour.h/.cpp`, tests, `CMakeLists.txt`, `VizEngine.h`. Sandbox: `Barrier`. No change of assets, unless the signal light needs one.

Steps of the chapter:
1. The barrier with a float that counts down, and then two of them and a state: why that gets ugly
2. `After()` and `Every()`
3. What a coroutine is, with a small example outside of the engine
4. `Task`, from the first `co_await` to the end
5. The behaviour runs its tasks
6. The barrier as one function
7. A task inside a task: moving the arm
8. Off, stop, end, copy, load
9. Tests

Roadmap: row 66c, note for 91 (waiting is not saved), note for 66d.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 66c-open / 66c-waiting / 66c-closed | The barrier at three times after one message | `capture.py`, same view |
| 66c-debugger or 66c-inspector | Only if it shows something that the text needs | |

## To try
- Compile time and binary size do not matter, but the error messages of a wrong `co_await` do: GCC and Clang should name what is missing

## Results
Engine done on 2026-12-27. Chapter, pictures, `shots/ch66c.py` and roadmap are open.

- 231 tests pass, 28 of them new, with GCC and Clang, each in Debug with AddressSanitizer and UBSan, and in Release. Also GCC Debug without them. The only leak report has 183 bytes, all inside the NVIDIA driver, as before.
- No new warnings with `-Wall -Wextra -Wpedantic`, GCC and Clang.
- Bit-identical to the version before, at frame 30: the test scene in Forward, Forward+ and Deferred, and the street in Forward.
- 41 switches between the two scenes with AddressSanitizer and UBSan, with messages, copies, a reload of the prefab files and `Remove()` while stories run: no errors.
- The real barrier, 60 frames per second, message at frame 20: up until frame 90, waits exactly 180 frames, down from 272 to 341, and the light blinks only while the arm moves. Also tried: a second message at 200 (closes at 383), a camera under the arm (stays open until it is free), off for 100 frames in the middle of the movement (everything 100 frames later), a changed prefab file while it waits (starts the 3 seconds again).
- I removed or changed 40 single lines, one after the other. A test notices 38 of them, five only after I had added checks. The other two only save time: that nobody is visited while nothing waits, and not in `LateUpdate`.

Cost, GCC Release (Debug), 10000 behaviours:
| What | Time |
|---|---|
| A coroutine that is called, runs and ends | 8 ns (83 ns), with one allocation of about 100 bytes. A virtual call: 1 ns |
| `co_await` of a task that ends at once | 9 ns (138 ns) |
| One that waits, per frame | 9 ns (500 ns), and the same again per fixed step |
| `Run()` | 30 to 90 ns, 224 bytes in 3 allocations. `After()`: 112 bytes in 2 |
| 10000 behaviours without a function while one other waits | 0.06 ms (3.7 ms) per phase. 0 if nothing waits |
- A behaviour without a story pays 8 bytes. `Behaviour` has 40.
- 60000 tasks that end at once, awaited in one loop, work with GCC in Debug, 100000 crash. With Clang, and with GCC in Release, a million work.

Wrong `co_await`:
- `co_await 3.0f`: GCC and Clang name all five types that work.
- `co_await task` with a variable: "expects an rvalue" (Clang), "cannot bind rvalue reference" (GCC). `std::move(task)` works, but only once.
- `MoveArm();` without `co_await`: warning from both. `Seconds{ 3.0f };` without `co_await`: warning only from Clang.
- A function with `co_await` that returns `void`: "unable to find the promise type for this coroutine" (GCC).

Decided while building:
- `Task::GoOn(deltaTime, isFixedStep)` knows itself when it goes on. So `Task` works alone, without a behaviour, and the state of the outermost task is in its promise.
- "Something waits" is one number for the whole program, not per class. Per class would need a behaviour to know its class. The search for on and off already visits all of them twice per frame, and costs more.
- A task always starts before `OnUpdate()`, also if its first line waits for `NextStep`.
- `Seconds{ 0 }`, `After(0, ...)` and `Every(0, ...)` mean the next frame, also in a pause.
- `Every()` keeps the rest, but if a frame was longer than the interval, it forgets the missed calls. Otherwise it would call in each frame afterwards, also in a pause.
- Numbers are unique in the whole program, so a copy with the number of its original cannot stop anything of its own. `Stop(0)` does nothing.
- In state Ended, `After()`, `Every()` and `Run()` do nothing and return 0.
- First the content of an entry goes, then its place in the list: a local object can stop the next one, as `Blinking` does.
- An exception ends the task or timer that it comes from.
- If `OnDisable()` throws at the end, what waits is destroyed a little later, when the component goes, but still before the behaviour itself.
- The barrier: `Range` is 1.5 m, measured in front of and behind the arm, along its whole length. A distance from the post would not know the other end of the arm, or would contain the switch.
- `Blinking` switches the light on at its end only in state On. Otherwise a removed barrier would keep its light, because stories end after `OnDisable()`.
- The light changes every 0.3 s, about 1.7 flashes per second.

Limits for the text:
- `IsOpen` in the inspector no longer moves the arm. It counts at the next start.
- A message always opens the barrier. Nobody can close it early.
- An endless loop without `co_await` stops the whole program.
- `Until` asks for the first time in the next frame, also if the condition is already true.
- `Seconds` does not keep the rest of the time. A loop with it gets slower than `Every()`.
- After a fixed step, `Seconds` already counts the frame of this step. So it can be up to one frame short.
- A pointer to a component must not live across a `co_await`. `TurnArm()` therefore looks for the arm in each step.
- If a system calls a function of a behaviour that uses `Stop()`, the local objects go at once, without the protection for removing that a phase gives (from reading the code).

Not tested: Windows and MSVC, a real key press.

## Open
Nothing.
