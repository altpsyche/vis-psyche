// Editor/src/SceneFiles.h
// Chapter 67e: Scene Documents — New, Open, Save and Save As, with their popups.
// Chapter 67f: Never Losing Work — asks after a crash, and when somebody else has changed the file.
// Chapter 70b: Values of Copies — FilePlace, which Save as Prefab uses too.

#pragma once

#include "Commands.h"
#include "Core/Recovery.h"
#include "Core/SceneDocument.h"
#include "Core/Theme.h"
#include "Panels/FilePlace.h"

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

		/** For Application::KeepScene(). */
		std::string KeepScene();

		void ShowMessage(const std::string& text);
		void DescribeOptions(VizEngine::FieldFile& file) { m_Recovery.DescribeOptions(file); }

		/** What is different at the parts of prefab copies. Up to half a second old (Chapter 69c). */
		const PartChangeMap& GetPartChanges() const { return m_Document.GetPartChanges(); }
		const std::vector<std::string>& GetChangedMaterials() const { return m_Document.GetChangedMaterials(); }  // Chapter 70c

	private:
		enum class Popup { None, Open, SaveAs, Question, Message, Recovery, FileChange };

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
		void DrawRecovery();
		void DrawFileChange();
		void DrawName(const Theme& theme);

		// Chapter 67f
		void CheckFile();
		bool WaitsForAnswer() const { return !m_ChangedPath.empty() && m_ChangedPath == m_Document.GetPath(); }

		SceneDocument m_Document;
		std::string m_Title;
		bool m_MayHaveChanged = false;
		double m_NextCompare = 0.0;

		std::function<void()> m_Next;  // What the user wanted to do, before the question came
		std::string m_Opening;         // Empty as soon as the scene is there
		bool m_CanQuit = false;

		// Chapter 67f
		Recovery m_Recovery{ Recovery::GetProjectFile() };
		bool m_HasRecovery = false;    // The user has not answered yet
		bool m_IsUnsaved = false;      // The scene that comes next is in no file
		std::string m_ChangedPath;     // A scene that has two versions now, ours and the one in the file
		double m_NextFileCheck = 0.0;

		// Only one is open at a time
		Popup m_Popup = Popup::None;
		bool m_IsNew = false;
		std::string m_Message;
		std::vector<std::string> m_Paths;  // Scenes, read when the popup opens
		ImGuiTextFilter m_Search;
		FilePlace m_Place;  // Chapter 70b
	};
}
