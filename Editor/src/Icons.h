// Editor/src/Icons.h
// Chapter 69: Scene Hierarchy — letters of the font "Font Awesome 6 Free" that are icons.
// Chapter 70: Inspector — more of them.
// Chapter 70d: Lists and Prefab References — Add, Grip and Remove.
// Chapter 71d: Gizmos — Common, Globe, Magnet, Move, Scale, Select and Turn.
// Chapter 71e: Placing — Drop and Surface.
// Chapter 71f: Play Mode — Hold, Keep, Play, Step and Stop.
// Chapter 71g: Game View — Numbers.
// Chapter 72: Asset Browser — Back, File, Film, Filter, Folder, Forward, Image, List, Palette, Shape, Star and Tiles.
// Chapter 72f: File Dialog — Up.
// Chapter 72i: Creating and Opening Projects — FolderOpen, Search and Warning.
// Chapter 72j: Building the Code — Build.

#pragma once

// Each icon has a number in Unicode, in a range that no language uses. The bytes are this number in UTF-8.
// All of them: https://fontawesome.com/v6/search?o=r&ic=free&s=solid
namespace Editor::Icons
{
	inline constexpr const char* Add = "\xEF\x81\xA7";         // f067 plus
	inline constexpr const char* Back = "\xEF\x81\xA0";        // f060 arrow-left
	inline constexpr const char* Build = "\xEF\x9B\xA3";       // f6e3 hammer
	inline constexpr const char* Bulb = "\xEF\x83\xAB";        // f0eb lightbulb
	inline constexpr const char* Camera = "\xEF\x80\xBD";      // f03d video
	inline constexpr const char* Circle = "\xEF\x86\x92";      // f192 circle-dot
	inline constexpr const char* Common = "\xEF\x89\x87";      // f247 object-group
	inline constexpr const char* Component = "\xEF\x84\xAE";   // f12e puzzle-piece
	inline constexpr const char* Cube = "\xEF\x86\xB2";        // f1b2 cube
	inline constexpr const char* Cubes = "\xEF\x86\xB3";       // f1b3 cubes
	inline constexpr const char* Drop = "\xEE\x92\xB8";        // e4b8 arrows-down-to-line
	inline constexpr const char* Eye = "\xEF\x81\xAE";         // f06e eye
	inline constexpr const char* EyeOff = "\xEF\x81\xB0";      // f070 eye-slash
	inline constexpr const char* File = "\xEF\x85\x9B";        // f15b file
	inline constexpr const char* Film = "\xEF\x80\x88";        // f008 film
	inline constexpr const char* Filter = "\xEF\x82\xB0";      // f0b0 filter
	inline constexpr const char* Folder = "\xEF\x81\xBB";      // f07b folder
	inline constexpr const char* FolderOpen = "\xEF\x81\xBC";  // f07c folder-open
	inline constexpr const char* Forward = "\xEF\x81\xA1";     // f061 arrow-right
	inline constexpr const char* Globe = "\xEF\x82\xAC";       // f0ac globe
	inline constexpr const char* Grip = "\xEF\x96\x8E";        // f58e grip-vertical
	inline constexpr const char* Hold = "\xEF\x81\x8C";        // f04c pause
	inline constexpr const char* Image = "\xEF\x80\xBE";       // f03e image
	inline constexpr const char* Keep = "\xEF\x82\x8D";        // f08d thumbtack
	inline constexpr const char* Link = "\xEF\x83\x81";        // f0c1 link
	inline constexpr const char* List = "\xEF\x80\xBA";        // f03a list
	inline constexpr const char* Lock = "\xEF\x80\xA3";        // f023 lock
	inline constexpr const char* LockOpen = "\xEF\x8F\x81";    // f3c1 lock-open
	inline constexpr const char* Magnet = "\xEF\x81\xB6";      // f076 magnet
	inline constexpr const char* Menu = "\xEF\x85\x82";        // f142 ellipsis-vertical
	inline constexpr const char* Move = "\xEF\x82\xB2";        // f0b2 up-down-left-right
	inline constexpr const char* Numbers = "\xEF\x82\x80";     // f080 chart-bar
	inline constexpr const char* Options = "\xEF\x87\x9E";     // f1de sliders
	inline constexpr const char* Palette = "\xEF\x94\xBF";     // f53f palette
	inline constexpr const char* Play = "\xEF\x81\x8B";        // f04b play
	inline constexpr const char* Remove = "\xEF\x80\x8D";      // f00d xmark
	inline constexpr const char* Reset = "\xEF\x83\xA2";       // f0e2 arrow-rotate-left
	inline constexpr const char* Scale = "\xEF\x90\xA4";       // f424 up-right-and-down-left-from-center
	inline constexpr const char* Search = "\xEF\x80\x82";      // f002 magnifying-glass
	inline constexpr const char* Select = "\xEF\x89\x85";      // f245 arrow-pointer
	inline constexpr const char* Shape = "\xEF\x97\xAE";       // f5ee draw-polygon
	inline constexpr const char* Sky = "\xEF\x9B\x84";         // f6c4 cloud-sun
	inline constexpr const char* Star = "\xEF\x80\x85";        // f005 star
	inline constexpr const char* Step = "\xEF\x81\x91";        // f051 forward-step
	inline constexpr const char* Stop = "\xEF\x81\x8D";        // f04d stop
	inline constexpr const char* Sun = "\xEF\x86\x85";         // f185 sun
	inline constexpr const char* Surface = "\xEF\x97\xBD";     // f5fd layer-group
	inline constexpr const char* Target = "\xEF\x81\x9B";      // f05b crosshairs
	inline constexpr const char* Tiles = "\xEF\x80\x8A";       // f00a table-cells
	inline constexpr const char* Turn = "\xEF\x8B\xB1";        // f2f1 rotate
	inline constexpr const char* Up = "\xEF\x81\xA2";          // f062 arrow-up
	inline constexpr const char* Warning = "\xEF\x81\xB1";     // f071 triangle-exclamation
}
