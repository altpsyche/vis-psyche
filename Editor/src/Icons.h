// Editor/src/Icons.h
// Chapter 69: Scene Hierarchy — letters of the font "Font Awesome 6 Free" that are icons.

#pragma once

// Each icon has a number in Unicode, in a range that no language uses. The bytes are this number in UTF-8.
// All of them: https://fontawesome.com/v6/search?o=r&ic=free&s=solid
namespace Editor::Icons
{
	inline constexpr const char* Bulb = "\xEF\x83\xAB";        // f0eb lightbulb
	inline constexpr const char* Camera = "\xEF\x80\xBD";      // f03d video
	inline constexpr const char* Circle = "\xEF\x86\x92";      // f192 circle-dot
	inline constexpr const char* Component = "\xEF\x84\xAE";   // f12e puzzle-piece
	inline constexpr const char* Cube = "\xEF\x86\xB2";        // f1b2 cube
	inline constexpr const char* Cubes = "\xEF\x86\xB3";       // f1b3 cubes
	inline constexpr const char* Eye = "\xEF\x81\xAE";         // f06e eye
	inline constexpr const char* EyeOff = "\xEF\x81\xB0";      // f070 eye-slash
	inline constexpr const char* Options = "\xEF\x87\x9E";     // f1de sliders
	inline constexpr const char* Sky = "\xEF\x9B\x84";         // f6c4 cloud-sun
	inline constexpr const char* Sun = "\xEF\x86\x85";         // f185 sun
}
