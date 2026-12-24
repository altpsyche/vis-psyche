---
name: grill-chapter
description: Interview the user about the design of a VizPsyche chapter before any code or text is written, and record the decisions in plans/chNN.md. Use when the user wants to grill, plan, scope or design a chapter ("grill session", "next chapter", "plan Ch49", "let's think through SSR"), or to stress-test an existing chapter plan.
---

# Grill a chapter

Goal: every decision that would change the engine code or the chapter text is made by the user before work starts. The output is `plans/chNN.md`. Do not write engine code or chapter text during a grill.

`BOOK` below is `VizEngine/docs/vis-psyche-docs` (a git submodule).

## 1. Read first

Never ask what the repository can answer. Read:

- `BOOK/ROADMAP.md`: the row of the chapter, its entry under "What the planned chapters still need", and the row after it.
- The last written chapter, especially "Limits of the Method" and "What's Next". That text is a promise to the reader.
- The engine code that the feature touches. For rendering work that is usually `SceneRenderer`, `RenderPath` and its three implementations, `RenderPassData.h`, `pbr_lighting.glsl` and `Sandbox/src/SandboxApp.cpp`.
- `plans/chNN.md`, if it exists. Continue from its open questions.

Then check two things:

- **Does the roadmap still hold?** It was written before the code around it. If a claim is wrong, say so and make it a question.
- **Is part of the feature already in the engine?** Then it is a coverage gap, and the chapter must teach the code that exists.

If the user names no chapter, take the first one marked Planned.

## 2. Order the decisions

List the open decisions, and put first the ones that others depend on. Go through this list and drop what does not apply:

1. **Core technique.** Which algorithm, and where in the frame does it run? What does it read and write?
2. **Scope.** What does the chapter leave out? What belongs to a later chapter?
3. **Render paths.** Does it work in Forward, Forward+ and Deferred? If not, what does the user see in the others?
4. **Special objects.** Instanced, transparent, background, the outline of the selected object.
5. **Interaction with existing effects.** Shadows, IBL and its intensity, SSAO, bloom, exposure. Look for light that is counted twice or scaled twice.
6. **API.** New classes, new accessors, who owns what, and the default (on or off).
7. **Failure cases.** First frame, resize, 0x0, path switch, shader that fails to load.
8. **Teaching.** The one idea the reader should keep. What to derive, what to only state. Whether the chapter is too long and should be split.
9. **Sandbox.** Which scene makes the effect obvious, and which controls it gets.
10. **Images.** Which real captures prove it works, with before and after pairs.
11. **Effect on the next chapter.** Does a choice here make it harder?

## 3. Ask

Use the `AskUserQuestion` tool for every question.

- Ask dependent decisions one at a time. Put questions in one call only if no answer changes another.
- Put the recommended option first, with "(Recommended)" in its label.
- The user may see only the dialog. Each question must stand alone: include the fact from the code that makes it a real choice.
- Each option says what it costs, not only what it gives. If one option has no real downside, it is not a question. Decide it and record it.
- Use `preview` when the options are easier to compare as code, a frame order or a panel layout.
- After each answer, check it against the code and earlier answers. If they conflict, say so and ask again. Do not accept a vague answer: ask what it means in the concrete case.
- If the user says "you decide", take the recommendation and record it as such.
- If a question depends on how something looks or how fast it is, say that it needs an experiment, and record it as one instead of guessing.

Stop when the remaining choices would not change the code or the text in a way the user cares about.

## 4. Record

Write `plans/chNN.md` after the first answer and update it after each one, so that a lost session loses nothing.

```markdown
# Ch NN: Title

Status: grilling | ready | done

## Goal
One paragraph: what the reader can do at the end.

## Decisions
| # | Question | Decision | Why |

## Review
Faults found in the decisions, and what they change in the code.

## Left out
What the chapter does not do, and where it goes instead.

## Work
Engine files to add or change. Then the chapter's steps, in teaching order.

## Images
| Name | Shows | How it is taken |

## To try
Experiments that settle a value or a look, with what decides the result.

## Open
Questions without an answer yet.
```

## 5. Attack the plan

Before you ask for approval, review the plan as if someone else had written it. Your own recommendations get the hardest look. Check against the code, not from memory:

- **Inputs.** Is each texture what the plan assumes: format, filter, space, who writes it, and when? Do all render paths supply the same data?
- **Numbers.** Calculate or test what can be tested without the engine, such as step sizes in pixels, error ranges or texture statistics.
- **Hidden dependence** on resolution, frame rate, scene scale or a default value.
- **Feedback.** If a frame reads the last one, what happens to a NaN, to energy, and after a resize?
- **Simpler and better.** Is there an option that was never offered? If it beats a decision, say that the recommendation was wrong and ask again.
- **Later chapters.** What will they have to undo? Read the roadmap rows that touch the same code.
- **Hacks.** List each one with its reason. Fix it, or name it as a limit in the chapter.

Record the findings under "Review" in the plan. A finding that changes a user's decision goes back to the user. Any other fix goes straight into the plan.

## 6. Close

Before setting the status to `ready`, check the plan against the rules in `CLAUDE.md`:

- The chapter uses only what Chapters 0 to NN teach.
- Code only accumulates. Nothing from an earlier chapter stops working.
- The roadmap agrees with the decisions. List the lines that must change.
- Every image is a real capture of the reader's program at that chapter, not a drawing.

Read the decisions back to the user in a short list, and ask for approval with `AskUserQuestion`. Do not start the implementation without it, and do not commit unless asked.
