# Ch 73b: Editing Actions

Status: done (code, text and pictures, 2026-12-30)

Belongs together with [ch73](ch73.md).

## Goal
The page "Actions" in the project settings edits `assets/input.json`: actions, their types, their keys, and the dead zone. You choose a key by pressing it, see at once if it works, and the running game uses it without a restart.

The idea to keep: **the game asks for an action, and the file decides about the key.** The editor only has to write the file, because the engine already looks for changes.

## Facts from the code
- `InputActions::ReloadChanged()` loads the file again since Ch 64, a few times per second. The note in the roadmap that it is read only once is wrong.
- `InputActions` keeps a sorted map with codes. The order of the file and the groups (up, down, left, right) are gone, so the editor cannot write the file from it.
- `Input::GetGamepadStick()` has already applied the dead zone of 0.2.
- Keypad, CapsLock, Pause and the mouse buttons 4 to 8 have codes, but no names in the file.
- `ReadCode()` (Ch 72d) already goes through the C++ files of the project, in a thread.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Layout | One tree: each action opens to its bindings, edited in place | User |
| 2 | Choosing a control | Press it, or take it from a list with a search | User |
| 3 | Live test | Yes, each action shows its value | User |
| 4 | Usual actions | A menu with Move, Look, Jump, Interact, Cancel, for keys and gamepad | User |
| 5 | Dead zone | An entry `deadZone` for each action | User |
| 6 | New name of an action | Show the lines of C++ that use the old one, with a click to the code editor. The code is not changed | User |
| 7 | One reader for the file | A class `InputFile` reads and writes it. `InputActions` builds its codes from that | Derived. Two readers would disagree one day |
| 8 | Form of the file | One line for each binding group of an action, in the order of the list, as in the files so far | Derived. Short differences in version control |
| 9 | Labels | The name in the file, and the letter of the user's keyboard if it is another one | Derived. The codes mean places on a US keyboard, so W is Z on a French one |
| 10 | Usual actions, where | A JSON file in the resources of the editor | Derived. As the templates (Ch 72i) |

## Review
- **Escape must be possible as a control**, so it cannot end the choice as it does in the preferences. A second click on the field or a click elsewhere ends it. A click on the waiting field means the left mouse button.
- **A gamepad makes no event**, and the editor sleeps while nothing happens (Ch 67c). It has to stay awake while it waits for a control or tests.
- **In the test, Space would press the button that has the focus**, and Ctrl+S would save. So the test is a switch. While it is on, shortcuts and the keyboard control of ImGui are off, as in the game panel.
- **`MouseMove` is 0 with a free cursor** (`ReadDevice`). The test reads the mouse itself.
- **Dead zone**: the control of a binding carries it, so `ReadDevice()` uses it once. Applying it in `Update()` would apply it twice, and would change the tests of Ch 64. For a button, it is the value from which it counts as pressed (0.5 without an entry), as in Godot.
- **A changed type** can make bindings impossible, such as a mouse wheel for a button. They stay in the file with a warning in the window, so that going back to the old type loses nothing.
- **Double use is not always a mistake.** The Sandbox uses A and D in one action, and Q in another. The warning is only a color and a tooltip.
- **Actions in C++** are found as text in `IsPressed("...")` and the four other functions. A name in a variable is not found. Named as a limit.
- **A broken file** is not replaced. The page says what is wrong and offers to open it.
- **Undo** is the one of Ch 73, with the text of this file as a second one.

## Left out
Other keys chosen by the player while the game runs. Several gamepads. Combinations such as Ctrl+S for a game. Rumble.

## Work
Engine: `Core/InputFile` (new), `Core/InputActions`, `Core/Input`. Editor: `Panels/ActionsPage` (new), `Core/ActionUses` (new), `resources/editor/actions.json`, `ProjectWindow`, `EditorApp`.

Steps: 1 `InputFile` and all names, 2 dead zone, 3 the tree and undo, 4 press to choose, 5 usual actions and live test, 6 the code of the game.

## Images
| Name | Shows |
|---|---|
| 73b-actions | The tree with Move opened |
| 73b-press | A binding that waits for a control |
| 73b-test | The live test with W and D held |
| 73b-code | The lines of code that ask for an action with an old name |

## To try
- A gamepad in the hidden display: a virtual device, or only the tests with an `InputFrame`.

## Open
Nothing.

## Results (code, 2026-12-30)
- All tests pass on Linux (Release and Debug) and in Wine.
- Tried in a hidden window: four directions in a row, Escape and the left mouse button as controls, conflict color, live test, rename with code lines, undo, change of type, search, link to a code line, broken file.
- Fault found: an ImGui button reacts when the mouse lets go. A left click as the answer started the waiting again (`m_IgnoresClick`). Good for Common Pitfalls.
- Fault found: a button action with four directions was accepted, but only "right" worked. `CheckControl()` now gets the part, and refuses it.
- Not tried: a real gamepad, a keyboard that is not American, and a real Windows computer.
