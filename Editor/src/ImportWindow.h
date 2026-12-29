// Editor/src/ImportWindow.h
// Chapter 72e: Importing Files — from the drop on the window to the new files: the question, the progress, and what comes after it.
// Chapter 72f: File Dialog — import without a drop, and the newest version of a file.

#pragma once

#include "Commands.h"
#include "Core/FileImport.h"
#include "Core/ImportSources.h"
#include "Core/Theme.h"
#include "Panels/AssetPanel.h"
#include "Panels/FileDialog.h"
#include "Panels/Picker.h"
#include "Panels/ViewportPanel.h"
#include "SceneFiles.h"

#include <glm.hpp>

#include <atomic>
#include <future>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace Editor
{
	struct ImportOptions
	{
		bool Ask = true;        // Also if nothing is in the way
		bool OwnFolder = true;  // For a model of several files
		bool Place = true;      // What was dropped on the viewport
	};

	class ImportWindow
	{
	public:
		ImportOptions Options;
		ImportSources Sources{ VizEngine::Paths::GetUserFile(".imports.json") };  // Chapter 72f

		ImportWindow(SceneFiles& scenes, AssetPanel& assets, ViewportPanel& viewport) : m_Scenes(scenes), m_Assets(assets), m_Viewport(viewport) {}
		~ImportWindow() { m_IsStopped = true; }

		/** From another program. The import begins with the next frames. */
		void OnDrop(const std::vector<std::string>& paths);

		// Chapter 72f
		void AddCommands(std::vector<Command>& commands);
		void OpenDialog(const std::string& folder);
		/** Files of the project get the contents that their sources have now. */
		void ImportAgain(const std::vector<std::string>& paths);

		/** Call it in each frame, after the panels. */
		void Draw(bool canChange, const Theme& theme);

		/** Then the editor must not slow down. */
		bool IsBusy() const { return m_Phase != Phase::None || m_Dialog.IsReading(); }

		void DescribeOptions(VizEngine::FieldFile& file);

	private:
		enum class Phase { None, Dropped, Searching, Asking, Copying, Placing };

		void Begin(const std::vector<std::string>& paths);
		void FindPlace();
		void SearchOthers();
		void Search();
		void TakePlan();
		void Copy();
		void End();
		void Place();
		void DrawQuestion(const Theme& theme);
		bool DrawTarget();
		void DrawFiles(const Theme& theme);
		void DrawProgress();

		SceneFiles& m_Scenes;
		AssetPanel& m_Assets;
		ViewportPanel& m_Viewport;

		Phase m_Phase = Phase::None;
		double m_Since = 0.0;
		ImportRequest m_Request;
		std::optional<glm::vec2> m_Place;  // Of the mouse, over the viewport
		ImportPlan m_Plan;
		std::vector<std::string> m_Targets;
		std::map<std::string, ImportChoice> m_Choices;  // Of the user, by the source. They stay if the folder changes
		bool m_WantsWindow = false;
		Picker m_Picker;

		// Chapter 72f
		FileDialog m_Dialog{ VizEngine::Paths::GetUserFile(".files.json") };
		std::string m_Folder = "assets";
		bool m_IsAgain = false;

		ImportCopy m_Copy;
		std::atomic<bool> m_IsStopped = false;
		std::future<ImportPlan> m_Search;  // Its destructor waits for the thread, so it comes last
	};
}
