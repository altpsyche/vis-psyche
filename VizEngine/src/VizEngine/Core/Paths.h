// VizEngine/src/VizEngine/Core/Paths.h
// Chapter 55: Projects and Paths — finds the files of the engine, the project and the user.
// Chapter 56: Asset Manager — Clean added.
// Chapter 65: Scene Runtime — GetStartScene added.
// Chapter 66d: The Game as a Library — GetGameLibrary added.
// Chapter 67b: The Editor Program — SetUserFolder added.
// Chapter 72d: Changing Files — GetProjectFile and SetStartScene added.
// Chapter 72i: Creating and Opening Projects — a program can open a project without a paths file, or none at all.
// Chapter 72j: Building the Code — ReadGameLibrary and SetGameLibrary added.
// Chapter 73: Project Settings — keeps everything that the project file says. SetProject replaces SetStartScene.
// Chapter 73c: Export — GetExport added.

#pragma once

#include <filesystem>
#include <string>
#include "VizEngine/Core.h"
#include "VizEngine/Core/ProjectSettings.h"

namespace VizEngine
{
	/**
	 * Every file belongs to one of three folders, wherever the program was started:
	 *   resources/...  the shaders of the engine
	 *   assets/...     the models and textures of the project
	 *   user folder    what the program writes, such as the log
	 */
	class VizEngine_API Paths
	{
	public:
		/**
		 * Find the folders. Runs before Log::Init(), which needs the user folder, so it cannot log.
		 * @param file The paths file. Without a name: the one that CMake wrote next to the program
		 * @return What went wrong, or an empty text
		 */
		static std::string Init(std::filesystem::path file = {});

		// Chapter 72i
		/**
		 * Without a paths file, for a program that knows where the engine is.
		 * @param projectFile Such as "/home/me/Game/Game.vizproject". Empty: no project, and nothing is in "assets/..."
		 * @return What went wrong, or an empty text
		 */
		static std::string OpenProject(const std::filesystem::path& projectFile, const std::filesystem::path& resources);

		/** The name in a project file, without opening it. Empty if it is none. */
		static std::string ReadProjectName(const std::filesystem::path& projectFile);

		/** The program itself. The working directory says nothing about where it is. */
		static std::filesystem::path GetProgramFile();

		/**
		 * The file on the disk for a path such as "assets/Duck.glb". An absolute path stays as it is.
		 * @return An empty path if the first folder is neither "resources" nor "assets"
		 */
		static std::filesystem::path Resolve(const std::string& path);

		/**
		 * True if the path begins with "resources" or "assets".
		 */
		static bool HasRoot(const std::string& path);

		/**
		 * One spelling for each path: without detours such as "a/../b", and with / on every system.
		 * Empty if Resolve() would refuse the path (Chapter 56).
		 */
		static std::string Clean(const std::string& path);

		/**
		 * A file in the user folder of the project, named after the program: ".log" gives "Sandbox.log".
		 * Creates the folder, not the file. Empty if that is not possible.
		 */
		static std::filesystem::path GetUserFile(const std::string& ending);

		/**
		 * For a program that opens many projects, but has only one log and one set of settings (Chapter 67b).
		 * Call it first. Then GetUserFile() works even if Init() fails.
		 * @param name Instead of the name of the project
		 */
		static void SetUserFolder(const std::string& name) { s_UserFolder = name; }

		static const std::string& GetProjectName() { return s_Project.Name; }

		/** The first scene of the project, such as "assets/scenes/sandbox.scene". Can be empty (Chapter 65). */
		static const std::string& GetStartScene() { return s_Project.StartScene; }

		/** Everything that the project file says (Chapter 73). */
		static const ProjectSettings& GetProject() { return s_Project; }
		/** After somebody has changed the file. Does not write it, and the folder of the assets stays the one from the start. */
		static void SetProject(const ProjectSettings& project) { s_Project = project; }

		/** Such as "/home/me/Game/Game.vizproject" (Chapter 72d). */
		static const std::filesystem::path& GetProjectFile() { return s_ProjectFile; }

		/** The library with the code of the game. Empty if the program contains its game itself (Chapter 66d). */
		static const std::filesystem::path& GetGameLibrary() { return s_GameLibrary; }
		/** See Engine::LoadGame() (Chapter 72j). */
		static void SetGameLibrary(const std::filesystem::path& file) { s_GameLibrary = file; }
		/** The library in a paths file, without opening it. Empty if the file is for another project (Chapter 72j). */
		static std::filesystem::path ReadGameLibrary(const std::filesystem::path& pathsFile, const std::filesystem::path& projectFile);

		/** "Release", "Test" or "Debug" if this is a finished game that the editor has exported. Otherwise empty (Chapter 73c). */
		static const std::string& GetExport() { return s_Export; }

		/**
		 * Text for the log and for libraries. On Windows, path.string() loses some characters.
		 */
		static std::string ToUtf8(const std::filesystem::path& path);

	private:
		static std::filesystem::path s_Resources;
		static std::filesystem::path s_Assets;
		static std::filesystem::path s_ProjectFile;
		static ProjectSettings s_Project;  // Chapter 73
		static std::filesystem::path s_GameLibrary;
		static std::string s_Export;  // Chapter 73c
		static std::string s_UserFolder;  // Empty: the one of the project
	};
}
