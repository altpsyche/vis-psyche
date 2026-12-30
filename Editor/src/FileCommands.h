// Editor/src/FileCommands.h
// Chapter 72d: Changing Files — what the user can do with files, the questions before it, and the window with the users of a file.
// Chapter 72f: File Dialog — Import and Import Again in the menu.
// Chapter 72h: New Assets — New Material and New Scene in the menu.

#pragma once

#include "Core/AssetUsers.h"
#include "Core/FileChanges.h"
#include "Core/Theme.h"
#include "Core/Visibility.h"
#include "Panels/AssetPanel.h"
#include "Panels/Picker.h"
#include "Panels/ViewportPanel.h"
#include "SceneFiles.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace Editor
{
	struct FileOptions
	{
		bool Ask = true;       // Before other files are written
		bool ShowCode = true;  // Lines of the game that name the file
	};

	class FileCommands
	{
	public:
		FileOptions Options;

		// Chapter 72f
		std::function<void(const std::string& folder)> Import;
		std::function<void(const std::vector<std::string>& paths)> ImportAgain;
		std::function<std::string(const std::string& path)> GetSource;  // Empty: nobody knows it
		std::function<void(const NewNames& names)> OnRenamed;
		std::function<void(const std::string& path)> SetStartScene;  // Chapter 73

		FileCommands(SceneFiles& scenes, AssetPanel& assets, const Visibility& visibility);

		/** The commands Rename, Duplicate and Delete of the menu Edit belong to the files while their panel has the focus. */
		void ShareCommands(std::vector<Command>& commands);

		/** The questions and the window, and the search for users. Call it in each frame. */
		void Draw(bool canChange, const Theme& theme);

		void DescribeOptions(VizEngine::FieldFile& file);

	private:
		void NewFolder(const std::string& folder);
		void NewMaterial(const std::string& folder, const std::vector<std::string>& pictures);  // Chapter 72h
		void NewScene(const std::string& folder);
		void Duplicate(const std::vector<std::string>& paths);
		void Rename(const std::string& path, const std::string& name);
		void Move(const std::vector<std::string>& paths, const std::string& folder);
		void Delete(const std::vector<std::string>& paths);

		std::string GetKeys(const std::string& command) const;
		void DrawMenu(const std::vector<std::string>& paths, const std::string& folder);
		void DrawQuestion(const Theme& theme);
		void DrawUsers(const Theme& theme);
		void DrawList(const std::set<std::string>& users, const std::vector<CodeLine>& code, const Theme& theme, bool canShow);

		void Ask(const NewNames& names);
		void Change(const NewNames& names, bool isMove);
		void DeleteNow();
		void Follow(const NewNames& names);

		SceneFiles& m_Scenes;
		AssetPanel& m_Assets;
		const Visibility& m_Visibility;
		UsersWatch m_Watch;
		const std::vector<Command>* m_Commands = nullptr;  // For the keys in the menu
		bool m_CanChange = true;

		// The question. One path in m_Deleted without a file: another file takes the place of a missing one
		enum class Question { None, Rename, Delete, Replace };
		Question m_Question = Question::None;
		bool m_IsNew = false;
		NewNames m_Names;
		std::vector<std::string> m_Deleted;
		std::set<std::string> m_Users;
		std::vector<CodeLine> m_Code;
		std::string m_Other;   // Takes the place of the deleted one
		std::string m_Fault;
		Picker m_Picker;

		std::string m_Shown;   // Whose users the window shows. Empty: closed
	};
}
