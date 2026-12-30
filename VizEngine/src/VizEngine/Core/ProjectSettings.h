// VizEngine/src/VizEngine/Core/ProjectSettings.h
// Chapter 73: Project Settings — everything that a project file says.
// Chapter 73e: Versions and Tools — also the version of the engine.

#pragma once

#include "VizEngine/Core.h"

#include <string>

namespace VizEngine
{
	/** The window that the player opens. The user can change it, see Settings (Chapter 55b). */
	struct ProjectWindow
	{
		enum ModeChoice { Windowed, Maximized, Fullscreen };

		std::string Title;  // Empty: the name of the project
		int Width = 1280;
		int Height = 720;
		int Mode = Windowed;
		bool Resizable = true;
		bool VSync = true;

		bool operator==(const ProjectWindow&) const = default;
	};

	struct ProjectSettings
	{
		std::string Name;
		std::string Assets;      // The folder, seen from the project file
		std::string StartScene;  // Such as "assets/scenes/main.scene". Can be empty
		std::string Icon;        // Such as "assets/icon.png". Can be empty
		std::string UserFolder;  // For the settings and the log of the player. Empty: the name of the project
		ProjectWindow Window;
		std::string Engine;  // The version that it was made for, such as "0.1". Empty: older than this entry (Chapter 73e)

		const std::string& GetTitle() const { return Window.Title.empty() ? Name : Window.Title; }
		const std::string& GetUserFolder() const { return UserFolder.empty() ? Name : UserFolder; }

		bool operator==(const ProjectSettings&) const = default;
	};

	/** Can a folder have this name on every system? */
	VizEngine_API bool IsFolderName(const std::string& name);

	/**
	 * Entries that are missing or make no sense have their default values.
	 * @param text The contents of a project file
	 * @return What is wrong with it, or an empty text. Then the project has a name
	 */
	VizEngine_API std::string ReadProject(const std::string& text, ProjectSettings& project);

	/**
	 * Only what is not a default. What others have written into the file stays there.
	 * @param text The old contents
	 */
	VizEngine_API std::string WriteProject(const std::string& text, const ProjectSettings& project);
}
