// Editor/src/SceneFiles.h
// Chapter 67e: Scene Documents — New, Open, Save and Save As, with their popups.

#pragma once

#include "Commands.h"
#include "Core/SceneDocument.h"
#include "Core/Theme.h"

#include <functional>
#include <string>
#include <vector>

namespace Editor
{
	class SceneFiles
	{
	public:
		SceneFiles();

		void AddCommands(std::vector<Command>& commands);
		void OnSceneLoaded();

		/**
		 * The name of the scene in the menu bar, and the popup that is open.
		 * @param hasInput The user has pressed something, so the scene may have changed
		 * @param isBusy Something is held or moves. The comparison waits until it is over
		 */
		void Draw(const Theme& theme, bool hasInput, bool isBusy);

		/** For Application::CanQuit(). If something is not saved, it asks, and quits after the answer. */
		bool CanQuit();

		void ShowMessage(const std::string& text);

	private:
		enum class Popup { None, Open, SaveAs, Question, Message };

		void New();
		void Open(const std::string& path);
		void Save();
		void SaveTo(const std::string& path);

		/** At once, or after the question whether to save. Not at all if the user cancels. */
		void WhenSaved(std::function<void()> next);
		void RunNext();

		void Show(Popup popup);
		void DrawOpen();
		void DrawSaveAs();
		void DrawQuestion();
		void DrawMessage();
		void DrawName(const Theme& theme);

		SceneDocument m_Document;
		std::string m_Title;
		bool m_MayHaveChanged = false;
		double m_NextCompare = 0.0;

		std::function<void()> m_Next;  // What the user wanted to do, before the question came
		std::string m_Opening;         // Empty as soon as the scene is there
		bool m_CanQuit = false;

		// Only one is open at a time
		Popup m_Popup = Popup::None;
		bool m_IsNew = false;
		std::string m_Message;
		std::vector<std::string> m_Paths;  // Scenes or folders, read when the popup opens
		ImGuiTextFilter m_Search;
		std::string m_Folder;
		std::string m_Name;
	};
}
