# Checklist for a Real Computer

The containers build, test and export, but they have no screen. Somebody goes through this list with the finished downloads, on a computer without this repository. Write down what is different from the text, and copy the report from **Help > About** into your answer.

You need a graphics card with OpenGL 4.6, and on Windows Visual Studio 2022 (17.14 or newer) or 2026 with "Desktop development with C++".

## The Editor

1. Unpack the engine into a folder with a space in its name, for example `My Tools`. Start `bin\Editor.exe`, on Linux `bin/Editor`. *The list of projects opens.* On Windows, a warning about an unknown program comes first: "More info", "Run anyway".
2. Look at the icon in the task bar and, on Windows, in the file manager. *A mauve letter V.*
3. Look at the start screen. *It has no message about missing tools.* If it has one, does the advice in it help?
4. Open **Help > About**. *Your graphics card and the version of the engine.*

## A First Game

5. **New Project...**, template "First Game". *The bar at the top ends, and the console shows no errors.*
6. Press F5. *The game runs, and gets keys and mouse.* F8 stops it.
7. Double-click the code file in the asset browser, change a number, and save. *The editor builds and loads the code by itself.*
8. Close the editor with the X of the window while something is not saved. *It asks.*
9. **File > Export...** as a zip file. Unpack it somewhere else, and start the game. *It runs, without the editor.*
10. If you have a second computer without Visual Studio, start the game there. *It runs too.*

## The Street

11. Unpack `Street`, and choose **Add a Project...** in the editor. *After the build, the street is there, and nothing is pink.*
12. Press F5, walk to the barrier, and press F at the switch. *It opens.*
13. Drag the window to another screen, change its size, and make it small and big again. *The picture follows, and the text is sharp.*

## At the End

14. Delete the folder of the engine. Settings and logs are still in `%APPDATA%\VizPsyche`, on Linux in `~/.local/share/VizPsyche`. Delete them too, if you want.
