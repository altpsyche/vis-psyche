# Ch 71c: Hiding and Locking

Status: done, not committed

## Goal
You can look into a room, because its ceiling is hidden in the editor. A click goes through the locked floor to the small thing behind it. One key shows only what is selected. The game and the scene file do not change. A new panel says what the picture costs: time of each pass, draw calls, triangles, objects.

Idea to keep: **the scene says what exists, the view says what you see of it.**

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | The eye in the tree | User: it hides only in the editor, next to a lock. Switching off for the game stays in the Inspector and gets a command with a key | As in Unity |
| 2 | Where it is remembered | User: in the user file, for each scene. No change of the scene, no undo step | As in Unity |
| 3 | Shadow and light of what is hidden | User: both stay. Only surface, icon and lines disappear | Shadow map and lights are made once for all views. The picture keeps the light of the game |
| 4 | What a lock prevents | User: only clicks and rectangles in the viewport. They go through it, also in the list of a right click | Tree and Inspector still work |
| 5 | Statistics | User: a panel, and the most useful lines in the overlay | One says that a scene is slow, the other says why |
| A | How the engine learns it | `RenderView::Hidden` and `RenderView::Locked`, two `entt::sparse_set`. The owner of the view fills them, with whole branches. The renderer only looks an entity up | No component, so no other view and no file sees it. The game view of 71e starts with empty ones |
| B | Instanced objects | `RenderView::VisibleInstances`, a list like `VisibleObjects`. Forward, Deferred, prepass and picking use it instead of searching the registry. The shadow pass keeps its own search | One place decides what a view shows, not four |
| C | State of a branch | The mark is on one entity, and everything below it follows. The eye of a child below a hidden entity is dim, and says which one hides it. A click on it shows that one | As the switch of Chapter 69, so nobody learns a second rule |
| D | Several lines | A click on the eye or lock of a selected line does it for all selected ones | As the switch of Chapter 69 |
| E | When icons are in the tree | Eye and lock only in the line below the mouse, and wherever they are set. A small sign at a closed branch with something hidden or locked inside. Option: always | Otherwise two columns of signs that say nothing |
| F | Only the selection | Shift+H shows only the selected branches, and again shows everything. Nothing is saved. What was hidden inside the selection appears too, and is hidden again afterwards. The viewport says that it is on, with a button to leave | As in Unity. Loading another scene ends it |
| G | Commands | Hide or Show (H), Show Only the Selection (Shift+H), Show Everything (Alt+H), Lock or Unlock (L), Unlock Everything (Alt+L), Switch On or Off (Alt+Shift+A). In the menu of a right click too | H, Shift+H and Alt+Shift+A as in Unity, Alt+H as in Blender |
| H | File | `.visibility.json` in the user folder, one group for each scene with two lists of IDs. Written at each change | A crash loses nothing. IDs of entities that are gone stay in the lists: they do no harm, undo can bring the entity back, and a missing prefab (Ch 69d) keeps its marks |
| I | New scenes and Save As | A scene without a path keeps the marks only in memory. Save As writes them for the new path | As the place of the camera |
| J | Outline of a hidden selection | None. The tree and the Inspector still show that it is selected | There is nothing to draw a line around |
| K | Draw calls and triangles | `Renderer` counts them in `Draw()` and `DrawInstanced()`. `SceneRenderer` takes the difference for each view and for the shadow map | One place. Passes that fill the whole picture do not go through it, and the panel says so |
| L | Names of the passes | `GPUTimer` and `CPUTimer` return all their times with names, in the order of the frame | The Sandbox has a list of names that must be changed for each new pass. The panel cannot forget one |
| M | Lines of the panel | Frame; GPU time of each pass of the viewport, and of what all views share; CPU time of each stage and system; draw calls and triangles; visible of all objects, objects in the shadow map; lights; entities, hidden, locked, switched off; triangles of the selection | |
| N | Lines of the overlay | Draw calls and triangles, objects, selection. Each has an option, all in the group "Viewport" | |
| O | Place of the panel | A tab next to the console, closed at first | Most users need it only sometimes |

## Review
- **Selected but locked:** the outline stays, because the tree can select it. Only picking looks at `Locked`.
- **The rectangle** takes everything it touches. With a locked floor it finally selects only the things on it.
- **SSR and SSAO** read the depth of this view, so they do not see hidden objects either. One frame after hiding, a reflection can still show the old picture (Ch 49). It is one frame, so nothing is done about it.
- **A shadow without an object** looks like a fault. The chapter shows it in a picture and gives the reason.
- **Undo:** the marks are IDs. A deleted entity that comes back is hidden again. IDs of parts of a prefab copy are made from the IDs in the prefab, so they are the same after loading.
- **Unpacking a copy** can give its parts other IDs. Try it, and name it as a limit if the marks get lost.
- **A missing prefab** (Ch 69d): its parts are not there, so cleaning up after loading would forget their marks. The code never cleans.
- **Shapes:** `DrawEntityShapes()` has to leave out hidden entities. It has 7 parameters already. Try to give it the view instead of the list of lines. The tests need a view without OpenGL then.
- **Isolation in a large scene:** everything except one branch is in the set. Measure with 1000 and 10000 entities. If it costs more than 0.1 ms, build the set only after a change.
- **Idle editor:** with fewer pictures per second the GPU runs slower, so the times in the panel get longer. A limit, as in Ch 67c.
- **Times of a hidden viewport:** no new picture, so the panel says that there is none, and does not show old numbers.
- **Shared rule for the switch column:** the old one with the eye goes away. A user who used it to switch things off finds a command with a key, and the check box in the Inspector.

## Left out
- Shadows and lights without the hidden objects: each view would need its own shadow map. Named in the limits
- Curves over time, and memory of the GPU: OpenGL has no common way to ask for it
- A lock against changes
- GPU time of the panels themselves

## Work
Engine:
1. `RenderView`, `SceneRenderer`: Hidden, VisibleInstances. Three render paths and the prepass use the list
2. `SelectionPass`: Locked, and no outline for what is hidden. `EntityShapes`
3. `Renderer` counts, `TimeAverages`, `GPUTimer`, `CPUTimer` return their times

Editor:
4. `Core/Visibility`: marks for branches, isolation, the file. Tests
5. `HierarchyPanel`: two columns. `EntityCommands`: commands. `ViewportIcons`, `ViewportPanel`: use the sets, line for isolation
6. `Panels/StatisticsPanel`, lines in the overlay, place in the layout

Sandbox: the table uses the names from the timers. Tests: branches, isolation, file, counters of times.

Then the chapter in the same order.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 71c-before | A house from above, with its roof in the way | Editor of 71b |
| 71c-hidden | The same with hidden parts. The shadows stay, the tree shows the eyes | Editor |
| 71c-lock | A rectangle over the floor of level 3 selects only the things on it | Editor |
| 71c-only | Only the selection, with the line in the viewport | Editor |
| 71c-below | Tree: a dim eye below a hidden entity, and the sign at a closed branch | Editor |
| 71c-statistics | The panel with the street | Editor |
| 71c-views | Sandbox: a hidden object in one view, and visible in the other | Sandbox, only if a check box for it is short |

## To try
- Cost of the sets with 1000 and 10000 entities, hidden and isolated
- Signs in the tree: only below the mouse, or always weak
- Keys H and L while flying and while typing

## Results
- 407 tests pass in Release and Debug. Hiding tried in Forward, Forward+ and Deferred. The Sandbox runs in all three. Not tried: Windows, DuckDuckRun in the editor, H and L while flying (the editor runs no shortcuts then).
- `Visibility::Update()` in Release, per frame. 1000 entities: 0.002 ms with one hidden branch, 0.02 ms with all hidden, 0.01 ms isolated. 10000 entities: 0.02, 0.5 and 0.6 ms. Copying the sets into the view is not in these numbers. The last two are above the 0.1 ms of the review, but need 10000 entities with almost all of them hidden, so the set is still made in each frame. A limit for the chapter.
- **Found while trying:** during isolation, the mouse over the eye of a hidden line ended the program. The tooltip looked for a marked parent, and there was none. Now there is a state `Outside` with its own text, and a click on such an eye brings the branch into the isolated ones.
- Undo of a deletion: the entity comes back hidden. Unpacking a copy keeps the marks of its parts. Marks are there again after a restart.
- H and Shift+H in the search field do nothing to the scene.
- Street, 838 x 631: 292 objects in view, 576 draw calls, 1 131 006 triangles; shadow map 387 and 685 811. Draw calls are more than objects, because the prepass draws each one too.
- Signs in the tree only below the mouse and where set. Option for always.
- The table of the statistics has a largest width, or the numbers are too far from their names in a wide panel.

## Open
Nothing.
