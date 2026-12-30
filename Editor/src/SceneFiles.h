// Editor/src/SceneFiles.h
// Chapter 67e: Scene Documents — New, Open, Save and Save As, with their popups.
// Chapter 67f: Never Losing Work — asks after a crash, and when somebody else has changed the file.
// Chapter 70b: Values of Copies — FilePlace, which Save as Prefab uses too.
// Chapter 70e: Undo System — looks for changes after each action, and goes back and forward.
// Chapter 71f: Play Mode — stands still while the game plays.
// Chapter 72: Asset Browser — opens a scene that somebody has chosen in another panel.
// Chapter 72c: Thumbnails — tells when a scene was saved.
// Chapter 72d: Changing Files — the open scene follows when files get other names, or are deleted.
// Chapter 72e: Importing Files — the open scene shows new contents of files.

#pragma once

#include "Commands.h"
#include "Core/FileChanges.h"
#include "Core/History.h"
#include "Core/PlayMode.h"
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
		explicit SceneFiles(Selection& selection);

		std::function<void(const std::string& path)> OnSaved;  // Chapter 72c

		void AddCommands(std::vector<Command>& commands);
		void OnSceneLoaded();

		/** After the question about unsaved changes, if there are any (Chapter 72). */
		void OpenWhenSaved(const std::string& path) { m_Wanted = path; }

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

		// Chapter 71f
		/** The game begins to change the scene. Until EndPlaying(), nothing is compared, and nothing is written. */
		BeforePlay StartPlaying();
		/** The scene is as before the start, with the same history. */
		void EndPlaying();
		/** A step for something that no input has caused. */
		void AddStep(const std::string& name) { Look(true, name); }

		void ShowMessage(const std::string& text);
		void DescribeOptions(VizEngine::FieldFile& file) { m_Recovery.DescribeOptions(file); m_History.DescribeOptions(file); }

		/** What is different at the parts of prefab copies, as of the last action (Chapter 69c). */
		const PartChangeMap& GetPartChanges() const { return m_Document.GetPartChanges(); }
		const std::vector<std::string>& GetChangedMaterials() const { return m_Document.GetChangedMaterials(); }  // Chapter 70c

		void OnProjectRenamed() { m_Recovery.MoveTo(Recovery::GetProjectFile()); }  // Chapter 73

		// Chapter 70e
		History& GetHistory() { return m_History; }
		std::string GetSceneName() const { return m_Document.GetName(); }
		void GoTo(size_t count);  // That many steps are done afterwards

		// Chapter 72d
		/**
		 * Move files, or let everybody use another file. Not while the game plays.
		 * @return What went wrong, or an empty text
		 */
		std::string ChangeFiles(const NewNames& names, bool isMove);
		/** Into the trash. @param others Who takes their place, if somebody does */
		std::string DeleteFiles(const std::vector<std::string>& paths, const NewNames& others);
		/** These files have new contents. What the engine does not notice itself is loaded again (Chapter 72e). */
		void TakeContents(const std::vector<std::string>& paths);
		std::map<std::string, std::string> GetUnsaved() const { return m_Document.GetUnsaved(); }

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

		// Chapter 70e
		void LookForChanges(bool hasInput, bool isBusy);
		bool Look(bool isAction, const std::string& name = "");
		void Follow(const NewNames& names, const std::function<bool(const std::string& file)>& isOther);  // Chapter 72d

		SceneDocument m_Document;
		std::string m_Title;
		bool m_IsPlaying = false;  // Chapter 71f
		bool m_MayHaveChanged = false;
		double m_NextCompare = 0.0;

		// Chapter 70e
		Selection& m_Selection;
		History m_History;
		int m_Looks = 0;           // In this frame and the next ones
		bool m_HasAction = false;  // Input that no step has come from yet
		bool m_IsSame = false;     // The game was built again, and the scene comes back as it was

		std::function<void()> m_Next;  // What the user wanted to do, before the question came
		bool m_IsNextDue = false;      // Chapter 72c
		std::string m_Opening;         // Empty as soon as the scene is there
		std::string m_Wanted;          // From another panel. Draw() asks and opens it (Chapter 72)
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
