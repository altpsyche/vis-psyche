---
name: write-chapter
description: Write or revise a chapter of the VizPsyche book from finished engine code, with diffs that apply to the reader's files. Use when the user asks to write, draft, extend or edit a chapter or a file in vis-psyche-docs/chapters, or to document an engine feature or coverage gap in the book.
---

# Write a chapter

`BOOK` is `VizEngine/docs/vis-psyche-docs`. The engine code must exist and work first. If it does not, use the `engine-feature` skill.

The reader knows C++ and basic graphics, has typed in every chapter so far, and has nothing else.

## 1. Get the reader's files

The engine and the reader's tree after the last chapter are the same, except for the list of chapters at the top of a file. A new chapter starts from the reader's tree before it, not from an engine that already has the feature:

```bash
python BOOK/build/replay.py --out <scratch>/before --at <previous chapter>
```

Apply the feature to a copy of that tree, build it there, and make the diffs from it. Never copy context lines from the engine.

Read the two previous chapters in full before writing, for tone and level of detail.

## 2. Structure

Follow the newest chapters. `48_SSAO.md` is the reference:

1. `\newpage`, the title, and two or three sentences that say what the chapter is about
2. **Introduction**: the problem, visible in the reader's current program, then "**This chapter's solution**"
3. **What We're Building**: table of files and classes
4. **Background**: only the theory that the code needs. Each formula gets a sentence in words
5. **Steps**: in an order where each one makes sense from the ones before. Shaders, effect class, render paths, `SceneRenderer`, `SandboxApp`, build files
6. **Build and Run**, for Windows and Linux
7. **Check it**: numbered actions with the expected result, and pictures
8. **What does it cost?** with measured numbers and the GPU they come from, if it matters
9. **Limits of the Method**
10. **Common Pitfalls**: table of symptom, cause and fix. Prefer mistakes that happened while building it
11. **Milestone**
12. **Exercises**: two or three, made from the limits. Each one is possible with what exists at this chapter, does not build what the next chapter builds, and ends with *Check:* and a result that the reader can see, measure or test. No solutions
13. **What's Next**, and the Next, Previous and Index links

## 3. Instructions the replay tool understands

- ``**Create `path`:**``, ``**Update `path`:**``, ``**Replace `Function()` in `path`:**``, ``**Delete these functions from `path`:**``, each followed by its block. The top of `build/replay.py` has the full list.
- Use a `diff` block for an update, with `...` on its own line between hunks. Give enough context that each hunk fits in only one place.
- Show new files completely. For a long file, split it with "Continue" and explain between the parts.
- A file that the reader downloads from our repository needs a link to a commit (`raw/<40 digits>/path`), not to `main`. A later chapter may change the file. The commit exists only after the engine is committed: write `main` first, and replace it before the book is committed.
- After each block, explain what is not obvious: why it is there, why in this order, what breaks without it. Do not repeat the code in words.

## 4. Style

- Plain English, short sentences, "we" for the engine and "you" for the reader.
- No forward references. "Chapter 49 will" belongs only in What's Next. `BOOK/build/forward.py` must find nothing.
- A change to a scene, prefab or material is a diff, like code. Only a new file is a download.
- No code that waits for a later chapter: no reserved fields, enum values, hooks or placeholders. A thing appears in the chapter that needs it, with the problem it solves.
- Refer back by chapter: "**Chapter 38**" for an idea the reader may want to look up.
- Say when something is an estimate or a simplification. Give numbers only if you measured them.
- Flows are Mermaid blocks with at most about 10 boxes and default colors. Pictures are real captures only: use the `chapter-images` skill.

## 5. Other files

- `BOOK/chapters/INDEX.md`, `BOOK/build/chapters.yaml`
- `BOOK/chapters/A_Reference.md`: the "As of Chapter NN" lists, file tables, class tree and topic table
- `BOOK/ROADMAP.md`: status, "Current State", and the entry under "What the planned chapters still need"
- The last chapter: its "Next" link says "(planned)"
- `CLAUDE.md`: the range of written chapters

Finish with the `check-chapter` skill.
