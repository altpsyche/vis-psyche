## VizPsyche Engine Book

Pedagogical C++ OpenGL renderer book. Each chapter = compilable engine state. Docs live in `VizEngine/docs/vis-psyche-docs/chapters/`. Ch0-73, Ch42b, Ch42c, Ch55b, Ch56b, Ch58b, Ch58c, Ch58d, Ch60b, Ch63b, Ch65b, Ch66b, Ch66c, Ch66d, Ch66e, Ch66f, Ch66g, Ch67b, Ch67c, Ch67d, Ch67e, Ch67f, Ch69b, Ch69c, Ch69d, Ch70b, Ch70c, Ch70d, Ch70e, Ch71b, Ch71c, Ch71d, Ch71e, Ch71f, Ch71g, Ch72b, Ch72c, Ch72d, Ch72e, Ch72f, Ch72g, Ch72h, Ch72i, Ch72j, Ch73b, Ch73c, Ch73d, Ch73e, Ch73f and Ch73g are written.

### Alignment Rules (Code ↔ Docs ↔ Roadmap)

These three things must stay in sync at all times:

**Code is additive across all chapters.**
The codebase represents the cumulative state of every chapter written so far. A class introduced in Ch10 still exists in its Ch10 form unless a later chapter explicitly extends or replaces it. The headers' `// Chapter N:` annotations record which chapter introduced a feature and which later chapters grew it. Code never regresses — it only accumulates.

**Docs are pedagogical and incremental.**
Each chapter teaches the reader how to build exactly that chapter's engine state from the prior chapter's state. A chapter must only use APIs and classes that exist at that chapter boundary — it cannot reach forward into code introduced later. The reader following Chapter N must be able to compile a working engine using only what Chapters 0–N teach.

**The engine is what the last chapter leaves the reader with.** `build/replay.py --compare` in the book must report no differences. Only the `// Chapter N:` list at the top of a file may differ. If they differ, the engine follows the book, and nothing from a later chapter moves into an earlier one.

**Roadmap (planned chapters) must be grounded in the existing code.**
Planned chapters describe features that either already partially exist in the source (coverage gaps, see below) or are genuinely new. A roadmap chapter must not assume APIs that don't exist yet without noting they will be introduced in that chapter. If the code is ahead of the docs, that is a coverage gap — not a forward reference.

**Forward reference rule**: A chapter must not reference any class, method, or API that isn't introduced until a later chapter. No chapter prepares code for a later one either: no reserved fields, enum values or hooks. `build/forward.py` in the book must find nothing. Validate before and after any doc edit. If something is unclear, discuss a fix in the book or the code.

### Coverage gap signal

A class that exists in the engine but is not taught in any file under `VizEngine/docs/vis-psyche-docs/chapters/` is a coverage gap. To find gaps, search the chapters for the class name, and check the `// Chapter N:` annotations in its header. These are the next doc chapters to write or the next roadmap stubs to flesh out. When a doc chapter references a concept that does not exist in the code, the code needs to be written first.
