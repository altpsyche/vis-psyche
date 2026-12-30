# Ch 73f: Release 0.1

Status: grilling, decisions so far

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

## Open
- Does the Windows build run in a container completely, with the Wine of Ubuntu?
- Debug information as a download of its own.
- Somebody with a real Windows tries the package before it is published.
