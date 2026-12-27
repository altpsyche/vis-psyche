---
name: check-chapter
description: Verify that a VizPsyche chapter, the engine and the roadmap agree - replay the book into a buildable tree, compare it with the engine, and check forward references, links, images and reference tables. Use after any edit to a chapter or to engine code that a chapter teaches, before committing or publishing, or when the user asks to validate, check or audit the book.
---

# Check a chapter

Read-only until the report is done. Then fix what the user wants fixed. `BOOK` is `VizEngine/docs/vis-psyche-docs`, NN the chapter.

## 1. Replay and build

```bash
python BOOK/build/replay.py --out <scratch>/replay --at NN --build
```

Required: 0 failed, 0 worked around, build ok. "Worked around" means a reader gets stuck there. Fix the chapter, not the tool. "Exact, but in more than one place" is acceptable only for the entries that were there before.

If the edit is in an early chapter, later diffs can lose their context lines. Then build every boundary from that chapter on, for example `--at 43-48 --build` for an edit in Chapter 43 when 48 is the last chapter.

## 2. Compare with the engine

```bash
python BOOK/build/replay.py --out <scratch>/replay --at NN --strict --compare
```

Required: "no differences". This works only for the last written chapter, because the engine holds the state after it. Only the comment at the top of a source file may differ: there, the engine lists the chapters of a file as `// Chapter N:` notes.

If a file differs, change the engine to match the book. Change a chapter only for a real fault in it, with what the reader knows at that point. Never move something from a later chapter into an earlier one.

## 3. Forward references

```bash
python3 BOOK/build/forward.py            # must find nothing
python3 BOOK/build/forward.py --unused   # code that waits for a later chapter
```

The first command finds names and chapter numbers. Only the next chapter may be named outside "What's Next". If it reports something, rewrite the sentence so that it is true and complete at NN. Do not add to its list of exceptions to silence it.

The second one needs judgment. A wrapper class may have a function that is not called yet. A field, a parameter, an enum value or a hook that only a later chapter needs is a fault: move it to the chapter that needs it.

The tools do not see vague promises. In the changed chapter, also:

- Search for "later", "will", "future", "foundation", "prepare". The text must give a reason that holds at NN.
- Statements about earlier chapters must be true. Open the chapter and look.

## 4. Text against code

- Every value in the text (defaults, slider limits, formats, texture units) matches the code.
- Each step under "Check it" was carried out in the running program.
- Numbers for cost were measured, and name the GPU.

## 5. Everything around the chapter

- All relative links and image paths exist. Every image of the chapter is used, and each has alt text.
- No download of a text file from `raw/main/`: the link names the commit of the chapter, and returns 200 after the push.
- At least one real capture. Pictures still show the current behavior.
- `INDEX.md`, `build/chapters.yaml`, `A_Reference.md` and the links of the previous chapter include the chapter.
- `ROADMAP.md`: status, "Current State", and no planned entry that is done or no longer true.
- `CLAUDE.md`: the range of written chapters.

## 6. Report

List each finding with file and line, the defect, and what a reader would experience, worst first. Say which checks passed and which you did not run, such as the build on Windows.

## Commit, only when asked

The book is a submodule. Commit there first, then commit the engine change together with the new submodule pointer. If the chapter downloads a new file from the engine repository, commit the engine code first, put that commit into the link, commit the book, and then commit the submodule pointer. Never push without being asked.
