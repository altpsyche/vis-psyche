# VizPsyche

VizPsyche is an open-source 3D graphics engine written in modern C++20 using OpenGL 4.6. A book explains it: each chapter adds one part, and the reader has a working engine after each one. The goal is an engine that you can build games with, and that you understand.

[![Demo Video](https://img.youtube.com/vi/-xGmiWWSl5c/maxresdefault.jpg)](https://youtu.be/-xGmiWWSl5c)

---

## Table of Contents

- [Documentation](#documentation)
- [Features](#features)
- [Prerequisites](#prerequisites)
- [Building](#building)
- [Running](#running)
- [The Editor](#the-editor)
- [Making a Release](#making-a-release)
- [Dependencies](#dependencies)
- [Troubleshooting](#troubleshooting)
- [License](#license)

---

## Documentation

The book is in its own repository, [vis-psyche-docs](https://github.com/altpsyche/vis-psyche-docs): start with the [chapter index](https://github.com/altpsyche/vis-psyche-docs/blob/main/chapters/INDEX.md). The [roadmap](https://github.com/altpsyche/vis-psyche-docs/blob/main/ROADMAP.md) shows what is done and what comes next. Here, the book is a submodule in `VizEngine/docs/vis-psyche-docs`. To clone it separately:

```bash
git clone --recursive https://github.com/altpsyche/vis-psyche-docs.git
```

---

## Features

**Rendering** (OpenGL 4.6)
- Physically based materials, image based lighting, shadows, HDR, bloom and color grading
- Three render paths to compare: Forward, Forward+ and Deferred
- Ambient occlusion and reflections in screen space, instancing, frustum culling, transparent and cut-out materials
- A computed sky with sun, moon and stars
- Several views of a scene in one frame, each with its own camera and size
- glTF 2.0 models

**Scenes and assets**
- Entities and components (EnTT), scene files and prefabs in JSON, an inspector for every registered component
- Shaders, textures, materials, prefabs and the code of a game are loaded again while the program runs

**Games**
- A game is a library. One player program starts any of them
- Behaviours, messages, timers and coroutines for game logic
- Input actions for keyboard, mouse and gamepad, fixed time steps

**Editor** (in progress)
- Starts with a list of your projects, and makes new ones from templates
- Builds the C++ code of a project in the background when you save a file, and loads it without a new start. A double click on a mistake opens your code editor
- New, Open, Save and Save As for scenes, with a question before changes are lost
- Unsaved changes come back after a crash, and survive a new build of the game
- A viewport with its own camera, and a console with the log
- A tree of all entities, with search and icons. Select one or several, drag them to another place, switch them on and off
- Create, group, duplicate, rename and delete entities. Copy and paste them through the clipboard of the system, also into another scene
- Change single parts of a prefab copy. The scene keeps what is different, and marks in the tree show it. Revert, apply to the prefab, or unpack
- Save scenes while a prefab file is missing. The copies repair themselves when the file is back, or use another file
- Change the components of one or many entities. Number fields calculate, each value has a way back to its default, and components can be copied
- See which values of a prefab copy are different. Bring one back, or write it into the prefab, so that all copies follow
- Change the values and textures of a material in the inspector, and see who shares it. Save writes it into its material file or prefab
- Give a component a list of values, or a field that points to a prefab or a scene, and drag the elements into another order
- Undo and redo every action, also those that write prefab files. A panel lists all steps, and a click goes to one of them
- Select in the viewport with a click, a rectangle or a list of everything below the mouse. An outline shows the selection, also behind walls, and the camera goes to it with F
- Lights, cameras and components of a game have icons in the viewport, and can draw their own shapes. A grid lies on the ground
- Hide and lock entities in the viewport, and see how many objects, triangles and milliseconds a picture takes
- Move, turn and scale with handles, in steps or by typing a number. Objects stand on what is below the mouse, drop to the ground with a key, and leave copies with Shift
- Play the game in the editor: hold it, go on step by step, and stop. Then the scene is as before, except for the changes that you keep
- A panel with the picture that the players see, in the shape of their screen. The game gets keys and mouse there until you take them back
- Find the files of the project in a browser with pictures of models, prefabs, materials, textures, skies and scenes, and drag them into the scene, onto objects and into fields. A model stands on what is below the mouse while you drag it
- Rename, move, duplicate and delete files. The scenes, prefabs, materials and models that use them are repaired. See who uses a file, and which files are unused or missing
- Import files with a drop on the window or with a file dialog. The editor finds what belongs to a model, asks if a file has the same name, and can import the newest version again
- Click a material file to change it with a preview, or several at once. Make new materials, scenes and prefabs in the browser, and a material from a set of textures with one click
- Set up the project in a window: name, first scene, icon, and how the window of the game starts. Choose the keys of the actions by pressing them, and test them without the game
- Export a finished game as a folder or zip file, with only the files that it uses, also from a terminal
- Projects know the version of the engine. The editor asks before it opens one of another version, and updates older ones
- See at the start if CMake or a compiler is missing, and the command that installs them
- Panels that dock, layouts with names, themes, preferences, and keys that you can change

**Not there yet**: physics, audio, text and user interface for games, and animation.

**Tested on**: Linux. A build with the compiler of Visual Studio 2022 passes all tests in Wine. The current version has not been tried on a real Windows.

---

## Prerequisites

### Windows

1. **Visual Studio 2022 (17.14 or newer) or 2026** with the "Desktop development with C++" workload installed.

2. **CMake 3.21 or later**. Either use the version bundled with Visual Studio, or download from https://cmake.org/download/.

3. **Git** for cloning the repository with submodules.

### Linux

You need GCC 11 or Clang 14 (or later), CMake 3.21 or later, and Git. GLFW is built from source, so it also needs the X11 and Wayland development packages:

```bash
# Debian, Ubuntu
sudo apt install build-essential cmake git pkg-config
sudo apt install libwayland-dev libxkbcommon-dev xorg-dev

# Fedora
sudo dnf install gcc-c++ cmake git
sudo dnf install wayland-devel libxkbcommon-devel libXcursor-devel libXi-devel libXinerama-devel libXrandr-devel

# Arch
sudo pacman -S base-devel cmake git
sudo pacman -S wayland libxkbcommon libxcursor libxi libxinerama libxrandr
```

## Building

### Linux

Run these commands in the repository root:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

For a release build, use `-DCMAKE_BUILD_TYPE=Release`.

### Windows, Option 1: Build Script (Recommended)

Open a terminal in the repository root and run:

```
.\build.bat debug
.\build.bat release
.\build.bat clean debug
.\build.bat clean release
.\build.bat install
```

`install` makes a package for games in `build\VizPsyche`, see [Installed Engine](#installed-engine). The script automatically detects your installed Visual Studio version.

### Windows, Option 2: Manual CMake

```
mkdir build
cd build
cmake -G "Visual Studio 17 2022" -A x64 ..
cmake --build . --config Debug
```

Replace "Visual Studio 17 2022" with your installed version:
- Visual Studio 2022: `"Visual Studio 17 2022"`
- Visual Studio 2026: `"Visual Studio 18 2026"`

### Windows, Option 3: Open in Visual Studio

After running CMake, open the generated solution:

```
cmake --open build
```

Or directly open `build\VizPsyche.sln`.

### Tests

The build makes the tests too. Run them in the repository root:

```bash
ctest --test-dir build --output-on-failure           # Linux
ctest --test-dir build -C Debug --output-on-failure  # Windows
```

---

## Running

The build makes three programs: `Sandbox` shows what the engine can do, `Editor` opens projects, and `Player` starts games.

You can run them from any folder. For the Sandbox, the file `Sandbox.paths.json` next to it says where the shaders and the assets are. It has absolute paths, so the build folder does not work on another computer.

The log, the settings and the places of the windows are in the user folder: `%APPDATA%\VizPsyche\Sandbox` on Windows, `~/.local/share/VizPsyche/Sandbox` on Linux. The editor has a folder `Editor` next to it.

### Windows

After a successful build, the output is located in:

```
build\bin\Debug\Sandbox.exe
build\bin\Debug\VizEngine.dll
build\bin\Debug\Sandbox.paths.json
```

Run the application:

```
cd build\bin\Debug
.\Sandbox.exe
```

For release builds, replace `Debug` with `Release`.

### Linux

The program and `Sandbox.paths.json` are in `build/bin/`. The engine library is `build/lib/libVizEngine.so`. There is no `Debug` or `Release` folder.

```bash
cd build/bin
./Sandbox
```

### Assets of the Sandbox

The scenes, prefabs and materials are in `Sandbox/assets/`. The models and most textures are not in this repository. Without them, the Sandbox runs, but what is missing is pink.

This command downloads the files from the Khronos Group, about 13 MB. Run it in the repository root. In PowerShell, write `curl.exe` instead of `curl`:

```bash
curl -L --create-dirs -o "Sandbox/assets/gltf-samples/Models/#1" "https://github.com/KhronosGroup/glTF-Sample-Assets/raw/5109ab2a499c5a2c784b86e460fa491d52256e25/Models/{Duck/glTF-Binary/Duck.glb,WaterBottle/glTF-Binary/WaterBottle.glb,GlassVaseFlowers/glTF-Binary/GlassVaseFlowers.glb,IridescentDishWithOlives/glTF/goldleaf_col.png,IridescentDishWithOlives/glTF/goldleaf_nrm.png,IridescentDishWithOlives/glTF/goldleaf_orm.png}"
```

The sky is from Poly Haven, 4.5 MB:

```bash
curl -L --create-dirs -o Sandbox/assets/polyhaven/qwantani_dusk_2_puresky_2k.hdr https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/qwantani_dusk_2_puresky_2k.hdr
```

The stones, bricks and houses are from there too. Download each set in the last row of the table under [License](#license) as glTF with 1K textures, and unpack it into a folder with its name, for example `Sandbox/assets/polyhaven/large_grey_tiles/`.

You can also use assets of your own: change the paths in `Sandbox/assets/materials` and `Sandbox/assets/prefabs`.

### Games

`Player` starts a game that is a library. `vizpsyche_add_game()` in CMake builds one, and writes a paths file next to the player:

```bash
build/bin/Player build/bin/MyGame.paths.json
```

The editor opens the same file. It can also open the project file of a game, and then it builds the code itself, see [The Editor](#the-editor).

### Installed Engine

A game does not need this repository. Install the engine into any folder:

```bash
cmake -B build-release -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build-release
cmake --install build-release --prefix ../VizPsycheEngine
```

The folder contains the library, the player, the editor, the shaders and the headers for games. You can move it. The `CMakeLists.txt` of a game:

```cmake
cmake_minimum_required(VERSION 3.21)
project(MyGame LANGUAGES CXX)

find_package(VizPsyche REQUIRED)
vizpsyche_add_game(MyGame MyGame.vizproject src/MyGame.cpp)
```

```bash
cmake -B build -DCMAKE_PREFIX_PATH=../VizPsycheEngine
cmake --build build
../VizPsycheEngine/bin/Player build/MyGame.paths.json
```

The editor does all of this for you: `../VizPsycheEngine/bin/Editor` makes a new project with these files, builds it and plays it.

The code of the game includes `<VizEngine/Game.h>`. It needs the same kind of compiler as the engine, GCC 14 or Clang 20 or newer. A Debug game runs in a Release engine.

---

## The Editor

![The editor with its preferences open, in front of a street scene](https://raw.githubusercontent.com/altpsyche/vis-psyche-docs/main/images/67d-dark.png)

```bash
build/bin/Editor                             # the list of projects, with the Sandbox
build/bin/Editor Sandbox/Sandbox.vizproject  # one project
build/bin/Editor --export Release Gems.vizproject  # a finished game, without a window
build/bin/Editor --pack update Gems.1.pack   # a pack that replaces files of a finished game
```

For a first game, click **New Project...**, choose the template "First Game", and wait until the bar in the menu bar is gone. Then press F5. This needs CMake and a compiler on your computer.

On Windows, the program is `build\bin\Debug\Editor.exe`. The scenes of the Sandbox need the files from [Assets of the Sandbox](#assets-of-the-sandbox).

| Input | What it does |
|-------|--------------|
| Right mouse button, with W A S D Q E | Fly. Shift is faster, the wheel changes the speed |
| Middle mouse button | Move the view sideways, up and down |
| Wheel | Go forward and back |
| Ctrl+N, Ctrl+O | New scene, open a scene |
| Ctrl+S, Ctrl+Shift+S | Save, save under another name |
| Ctrl+L | Show or hide the lines of lights and cameras |
| Click, Shift+click, Ctrl+click in the hierarchy | Select one or several entities |
| Drag in the hierarchy | Change order and parent |
| Arrows, Ctrl+A, Escape in the hierarchy | Move, select all, select nothing |
| Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+Shift+V | Cut, copy, paste entities, paste below the selected one |
| Ctrl+D, Ctrl+G | Duplicate, group |
| F2, Ctrl+D, Delete in the asset browser | Rename, duplicate, move into the trash |
| F2, Delete | Rename, delete |
| F5, F8 | Play the game, stop it |
| Ctrl+B | Build the code of the game |
| Ctrl+Shift+Q | Back to the list of projects |
| Ctrl+Shift+, | Project settings |
| Ctrl+, | Preferences |
| F1 | The book |
| Ctrl+Q | Quit |

In the player, Alt+Enter goes to fullscreen and back.

You can change the Ctrl keys in the preferences, on the page **Keys**. Preferences, themes and layouts are files in the user folder, in `VizPsyche/Editor`.

The editor never writes into your scene files on its own. It keeps a copy of what is not saved in the user folder, and asks after a crash whether you want it back.

### Example: The Street

[Examples/Street](Examples/Street) is a small project: a street at night to walk through, with a barrier, switches and lamps. It is not part of the normal build. Open `Examples/Street/Street.vizproject` in the editor, which builds the code. Its [README](Examples/Street/README.md) says where the models come from.

---

## Making a Release

One command builds the engine for Linux and Windows, runs all tests, tries the packages, and writes the downloads into `build/release/out`. It needs a Linux computer with Docker, Git and CMake, about 10 GB on the disk, and the files of the example, see above:

```bash
cmake -DACCEPT_MICROSOFT_LICENSE=ON -P Packaging/Package.cmake
```

The option says that you accept the [license of the Visual Studio Build Tools](https://visualstudio.microsoft.com/license-terms/vs2022-ga-diagnosticbuildtools/). The compiler for Windows is downloaded from Microsoft and runs in Wine, in a container. To make only the package for Linux, write `-DSYSTEMS=linux` instead. A release is made from what is committed. To try something before, add `-DDRAFT=ON`.

What cannot be tested in containers is in [Packaging/CHECKLIST.md](Packaging/CHECKLIST.md).

---

## Dependencies

GLFW, GLM, Dear ImGui, spdlog, tinygltf, EnTT and doctest are git submodules in `VizEngine/vendor/`. stb_image and GLAD are part of this repository. CMake downloads the submodules when it configures.

| Library | Purpose |
|---------|---------|
| GLFW 3.3+ | Window creation and input handling |
| GLAD | OpenGL 4.6 function loader |
| GLM | Mathematics library (vectors, matrices, transformations) |
| Dear ImGui | Immediate mode graphical user interface |
| spdlog | Fast C++ logging library |
| stb_image | Single-header image loading |
| tinygltf | glTF 2.0 Model Loading |
| EnTT | Entity-component system |
| doctest | Tests |

To update the libraries manually:

```
git submodule update --init --recursive VizEngine/vendor
```

The book is a submodule too, in `VizEngine/docs/vis-psyche-docs`. The build does not need it. To get it, run `git submodule update --init VizEngine/docs/vis-psyche-docs`.

---

## Troubleshooting

### "Could not find any instance of Visual Studio"

CMake cannot locate Visual Studio. Verify that:
- Visual Studio is installed with the "Desktop development with C++" workload
- You are using a supported version (2022 from 17.14 on, or 2026)

### Submodule directories are empty

Run:

```
git submodule update --init --recursive VizEngine/vendor
```

### Missing DLL error when running Sandbox.exe

The build places `VizEngine.dll` alongside `Sandbox.exe`. If you moved the program, move the DLL with it.

### Shaders, textures or models are not found

The log names the full path of each missing file. If you moved the repository, delete the `build` folder and build again.

### OpenGL errors or black screen

- Update your GPU drivers
- Verify your GPU supports OpenGL 4.6
- Check the console output for shader compilation errors

### Linker errors (unresolved external symbols)

- Clean the build directory and rebuild: `.\build.bat clean debug` on Windows. On Linux, delete `build/` and build again
- Verify all source files are listed in `VizEngine/CMakeLists.txt`

---

## License

This project is licensed under the MIT License. See the [LICENSE](LICENSE) file for details.

Third-party libraries and assets keep their own licenses. The libraries in `VizEngine/vendor/` include their license texts.

The Sandbox uses these assets:

| Asset | Source | License |
|-------|--------|---------|
| Duck | [glTF Sample Assets](https://github.com/KhronosGroup/glTF-Sample-Assets), © 2006 Sony | [SCEA Shared Source License 1.0](https://spdx.org/licenses/SCEA.html) |
| Water Bottle | [glTF Sample Assets](https://github.com/KhronosGroup/glTF-Sample-Assets), by Microsoft | [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/legalcode) |
| Glass Vase with Flowers | glTF Sample Assets | CC0 1.0 |
| Gold leaf | glTF Sample Assets, textures of Iridescent Dish with Olives, © 2020 Wayfair, LLC | CC BY 4.0 |
| Qwantani Dusk 2 Puresky (HDRI) | [Poly Haven](https://polyhaven.com/a/qwantani_dusk_2_puresky) | CC0 |
| Ground, bricks and houses | Poly Haven: [large_grey_tiles](https://polyhaven.com/a/large_grey_tiles), [medieval_red_brick](https://polyhaven.com/a/medieval_red_brick), [white_sandstone_bricks_03](https://polyhaven.com/a/white_sandstone_bricks_03), [modular_factory_facade](https://polyhaven.com/a/modular_factory_facade), [modular_urban_apartments_facade](https://polyhaven.com/a/modular_urban_apartments_facade) | [CC0](https://polyhaven.com/license) |

None of them is in this repository. **Assets of the Sandbox** above says how to get them.
