@NAME@
======

An engine for 3D games in C++, with an editor. The book explains how each part of it was made:
https://github.com/altpsyche/vis-psyche-docs


Start
-----

Windows    bin\Editor.exe
Linux      bin/Editor

There is no installer. Put this folder anywhere, and delete it when you do not need it any more.

Click "New Project...", choose the template "First Game", and wait until the bar at the top is gone.
Then press F5. "Export..." in the menu "File" makes a game for your players.


What you need
-------------

A graphics card with OpenGL 4.6.

To build the code of a game:
Windows    Visual Studio 2022, version 17.14 or newer, with the part "Desktop development with C++"
Linux      CMake 3.21 and GCC 11.4, or newer. The first screen of the editor shows the command for them

If nothing at all happens on Windows when you start the editor, the runtime of Visual C++ is missing.
Visual Studio brings it. You can also get it here: https://aka.ms/vs/17/release/vc_redist.x64.exe

Windows warns you at the first start, because this program is not signed. Choose "More info" and "Run anyway".
On Linux, the system has to be as new as Ubuntu 22.04.


More
----

An example, a street at night to walk through, is a download of its own. Unpack it, and choose
"Add a Project..." in the editor.

If something does not work: "About" in the editor has a report that you can copy, and a button that leads to
the list of problems.

Licenses: see LICENSES.txt, and "About" in the editor.
