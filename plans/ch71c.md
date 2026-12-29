# Ch 71c: Hiding and Locking

Status: grilling. Two decisions were made while planning 71b, the rest is open.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | The eye in the tree | User: it hides only in the editor, next to a lock. Switching off for the game stays in the Inspector and gets a command with a key | As in Unity |
| 2 | Where it is remembered | User: in the user file, for each scene, next to the places of the camera. No change of the scene, no undo step | As in Unity for hiding |

## Open
- What hiding does to shadows and lights
- Which statistics the overlay shows
- Whether the tree can still select what is locked, and what happens to locked parts of copies
