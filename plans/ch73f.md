# Ch 73f: Release 0.1

Status: done (engine and chapter written, not committed)

## Goal
Somebody who has never seen this repository downloads the engine for Windows or Linux, starts the editor, opens the
example project, and builds a game of their own. No engine build is needed.

## Facts (checked 2026-12-30)
- **Linux.** The engine builds in Ubuntu 22.04 with GCC 11 and with GCC 12 (it needs `pkg-config` too, which the README does not list). Editor, player and library then need glibc 2.34 instead of 2.43. All 596 tests pass in the container. Godot's newer build container has the same glibc 2.34.
- **Compiler of the user.** The package from GCC 11 asks for GCC 11.4 or newer. A game from GCC 16 loads into that engine (the test LoadGame passes). A package from GCC 14 would exclude the standard compilers of Ubuntu 22.04 and 24.04.
- **Clang games are refused** by a GCC engine, on purpose (type names differ, Ch 66d).
- **Windows needs MSVC.** The package compares the kind of compiler. One from `clang-cl` is "ClangMSVC" and refuses each user of Visual Studio. So the way we test in Wine cannot make the release.
- **Size on Linux**: 17 MB without debug information, not compressed.
- **Runtime of Visual C++**: it must be at least as new as the newest compiler of any part (Microsoft). An old copy next to our editor would win over the newer one of the system, and a game from a newer Visual Studio could crash. Only licensed users of Visual Studio may pass the files on.
- **GitHub**: the repository is public, so the normal runners cost nothing. At the moment no job starts: "your account is locked due to a billing issue".
- **Street scene**: uses `Spin` only for the Duck (SCEA), and `Barrier`, `Switch`, `Lamp`. `sandbox.scene` uses `Spin`, four of the houses and `lamp.prefab`, but no barrier or switch. So houses are needed in both places.
- **Poly Haven** (CC0) allows files in a download, without credit. The gold leaf (CC BY 4.0) is not in the street.

- **Windows works on Linux.** `cl.exe` of Visual Studio 17.14 in Wine 11.23 builds the whole engine in 92 s, without errors. All 593 tests pass in Wine, with the DLLs of Microsoft next to the program. The project `Tests/installed` builds against the package (15 MB). Needed: `CMAKE_SYSTEM_NAME=Windows`, `CMAKE_TRY_COMPILE_CONFIGURATION=Release` (`mt.exe` fails in the Debug probe), no debug information yet.
- **Visual Studio before 17.14 is too old**: with 17.0, 17.4 and 17.8, EnTT does not compile. 17.9 to 17.13 were not tried. Users need at least 17.14, because the package asks for the compiler of the engine or a newer one. So the README is wrong with "Visual Studio 2019".
- **Already there**: the start screen shows the version, and the export shows the needed glibc (Ch 73c). Both were described as missing in the question about the editor. The About window stays (licenses, system, graphics card), the glibc line needs no work.
- **CMake on Windows**: Visual Studio brings its own, but not in `PATH`. `GameBuild` starts `cmake` from `PATH`.
- **Poly Haven has a rubber duck** (`rubber_duck_toy`, CC0, 0.7 MB). It replaces the one of Khronos in the street.

## Decisions
| # | Question | Decision | Why |
|---|---|---|---|
| 1 | Where is the release built? | Both on this Linux computer. Linux: container with Ubuntu 22.04 and GCC 11. Windows: `cl.exe` of 17.14 in Wine, with `msvc-wine` (license accepted by the user). Not on GitHub, which is blocked | User |
| 2 | Street scene | Moves to `Examples/Street`, a project with its own game library. Houses are copied, because `sandbox.scene` uses them too | User |
| 3 | Example project | A download of its own, with the Poly Haven files. The repository still gets none | User |

| 4 | Windows build | In a container as well: Ubuntu 24.04 with Wine 9 and Visual Studio 17.14 from `msvc-wine`, at a fixed commit | Works, see "Tried". Nothing is installed on the computer |
| 5 | Debug information | Downloads of their own | Linux 84 MB and Windows 22 MB, while the engines have 4 and 5 MB. Without them, nobody could read a crash from somebody else |
| 6 | One command | `cmake -P Packaging/Package.cmake`. It builds both containers, runs all tests in them, packs, and writes the checksums. The license of Microsoft has to be accepted with an option | CMake is the only tool that each reader has. A release without tests should not be possible |
| 7 | Clean computers | The packages make and export a game in containers with Debian 12 and Fedora before they count as finished | Finds what is missing on a computer that is not ours |
| 8 | Runtime of Visual C++ for the editor | Not in the package. The page of the release and the README link to the installer of Microsoft | An old copy next to the editor would win over a newer one. Who has Visual Studio has it already |

| 9 | Player in the street | Walks at eye height: W A S D and mouse, F at the switches. A box as the limit, no physics | User |
| 10 | Icon of the editor | Rendered by our engine, a mauve object. Two or three versions, the user chooses | User |
| 11 | Real Windows | Somebody whom the user knows, with a checklist that works without help | User |

## Tried (2026-12-30)
- **Windows in a container**: 65 s for the build. All 605 tests pass. They need the DLLs of Microsoft next to the program (Wine 9 ignores them in `WINEPATH`), CMake for Windows, the environment of the compiler, and a UTF-8 locale.
- **Debug information on Windows**: `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded` with `/DEBUG /OPT:REF /OPT:ICF` gives `.pdb` files without the compiler problems of the other format.
- **Linux**: 84 s with `-g`. No `-ffile-prefix-map`: a test finds its files with `__FILE__`. The paths in the programs start with `/source`, which names only the container.
- **Sizes, packed**: Linux 3.6 MB, Windows 4.6 MB.
- **Clean systems**: the Linux package exports a game in Debian 12 and in Fedora, with their own compilers.

## Built (2026-12-30, engine half, not committed)
- The folder is `Packaging`, not `Release`: `.gitignore` ignores every `Release/` folder, so the scripts would have been missing from the repository without a message.
- `wineserver --persistent` returns 2 if the server of `wineboot` still runs. `wineserver --wait` comes before it.
- Linux: 608 tests and InstalledEngine pass in the container, the street exports in Debian 12 and Fedora 43. Windows: 605 tests pass in Wine, the street exports. With finished images, Windows takes 90 s, all of Linux with the clean systems under 4 minutes including their first build.
- A failed test stops the script (seen by accident with `__FILE__`).
- The exported street: the barrier stops the player, F opens it, they walk on. The Sandbox runs without missing files or unknown components after the move.

## Review
- **The working folder must not decide what is in a release.** The script copies the files that git knows (`git ls-files --recurse-submodules`), and stops if something is not committed. Only the files of Poly Haven come from the folder, because they are not in the repository.
- **Moving means deleting.** `Barrier` and `Switch` leave the Sandbox, with `street.scene`, `barrier`, `switch`, `street_lamp`, `pavement` and `house_low`. `Lamp` and `Spin` stay in both, because `lamp.prefab` and `sandbox.scene` use them. The section "Scene" of the Sandbox stays, with one scene in it.
- **Earlier chapters do not change.** They take their pictures at their own state, where the street still is in the Sandbox.
- **`replay.py`** knows the Poly Haven folders only below `Sandbox/assets`. It has to link them for `Examples/Street` too.
- **The street is not part of the normal build.** It is built with the package, like the game of a user. So a mistake in the package shows itself in the release script, which builds and exports the street on both systems.
- **Input in the street**: the mouse turns the camera at once, so the cursor is captured. Escape lets it go, a click takes it back. In the editor, the panel of the game does this already (Ch 71g).
- **Limits of the walk** are a box in the inspector. The closed barrier stops the player 1.8 m before the arm (changed while building: walking through it looked broken). Physics comes in Ch 74.
- **Icon on Windows**: a resource file with the name `GLFW_ICON`, which GLFW also uses for the window. On Linux, Wayland shows an icon only with a `.desktop` file. The package is a folder and installs nothing, so it has none. To name as a limit.
- **Windows warns about unknown programs** (SmartScreen), because the package is not signed. A certificate costs money. To name as a limit, and in the checklist.
- **Licenses**: Roboto (Apache 2.0) and Cousine (SIL Open Font License, says the font itself) need their texts.
- **The rule "CI has built it"** in the roadmap becomes "the release script has built and tested it with MSVC and GCC", as long as GitHub is blocked.

## Left out
- Publishing: when Ch 73g has been built with the package.
- Installer, signing, automatic updates, ARM, macOS.

## Work
Move: the street to `Examples/Street`, with `Street.cpp` (Spin, Barrier, Switch, Lamp, new: Walker), project file, `CMakeLists.txt`, README, the rubber duck of Poly Haven.
New: `Packaging/Package.cmake`, `Packaging/linux/`, `Packaging/windows/` and `Packaging/check/` (Dockerfile and build script each), `Packaging/README.txt` for the package, `Packaging/CHECKLIST.md`, icon and resource file of the editor, license texts of the fonts.
Changed: `Editor/CMakeLists.txt`, `Editor/src/Main.cpp` (icon), `Sandbox/src/SandboxApp.cpp`, `.gitignore`, `build.bat` without Visual Studio 2019, `replay.py`.
Steps: 1 the street as a project, 2 walking, 3 icon and licenses, 4 Linux in a container, 5 Windows in a container, 6 one command, 7 clean systems and the checklist.
Downloads: `VizPsyche-0.1.0-linux-x64.tar.xz`, `VizPsyche-0.1.0-windows-x64.zip`, the same names with `-debug`, `VizPsyche-0.1.0-street.zip`, `SHA256SUMS`.

## Images
| Name | Shows | How it is taken |
|---|---|---|
| 73f-street | The street in the editor from the package | Package and downloaded example |
| 73f-game | The exported street while somebody walks, with the rubber duck | Exported game |
| 73f-release | The folder with all downloads after the script | Terminal |
| 73f-icon | The icon | Rendered by the engine |

## To try
- Two or three versions of the icon. The user chooses.
- Walking speed and the size of the box.
- The example builds in Wine and exports there.

## Open
- Who tries it on a real Windows: the user asks somebody.
- Before publishing: a reader who follows three chapters (rule in the roadmap), and the playtest of DuckDuckRun.
