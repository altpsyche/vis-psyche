// VizEngine/src/VizEngine/Core/Paths.h
// Chapter 55: Projects and Paths — finds the files of the engine, the project and the user.
// Chapter 56: Asset Manager — Clean added.
// Chapter 65: Scene Runtime — GetStartScene added.
// Chapter 66d: The Game as a Library — GetGameLibrary added.
// Chapter 67b: The Editor Program — SetUserFolder added.
// Chapter 72d: Changing Files — GetProjectFile and SetStartScene added.

#pragma once

#include <filesystem>
#include <string>
#include "VizEngine/Core.h"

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
		 * A file in the user folder, named after the program: ".log" gives "Sandbox.log".
		 * Creates the folder, not the file. Empty if that is not possible.
		 */
		static std::filesystem::path GetUserFile(const std::string& ending);

		/**
		 * For a program that opens many projects, but has only one log and one set of settings (Chapter 67b).
		 * Call it first. Then GetUserFile() works even if Init() fails.
		 * @param name Instead of the name of the project
		 */
		static void SetUserFolder(const std::string& name) { s_UserFolder = name; }

		static const std::string& GetProjectName() { return s_ProjectName; }

		/** The first scene of the project, such as "assets/scenes/sandbox.scene". Can be empty (Chapter 65). */
		static const std::string& GetStartScene() { return s_StartScene; }
		/** After its file got another name. Does not change the project file (Chapter 72d). */
		static void SetStartScene(const std::string& path) { s_StartScene = path; }

		/** Such as "/home/me/Game/Game.vizproject" (Chapter 72d). */
		static const std::filesystem::path& GetProjectFile() { return s_ProjectFile; }

		/** The library with the code of the game. Empty if the program contains its game itself (Chapter 66d). */
		static const std::filesystem::path& GetGameLibrary() { return s_GameLibrary; }

		/**
		 * Text for the log and for libraries. On Windows, path.string() loses some characters.
		 */
		static std::string ToUtf8(const std::filesystem::path& path);

	private:
		static std::filesystem::path s_Resources;
		static std::filesystem::path s_Assets;
		static std::filesystem::path s_ProjectFile;
		static std::string s_ProjectName;
		static std::string s_StartScene;
		static std::filesystem::path s_GameLibrary;
		static std::string s_ProgramName;
		static std::string s_UserFolder;  // Empty: the name of the project
	};
}
