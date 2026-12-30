// Editor/src/ProjectSettingsWindow.h
// Chapter 73: Project Settings — everything that belongs to the project, and not to a scene.
// Chapter 73b: Editing Actions — one more page.
// Chapter 73c: Export — TakeChange added.

#pragma once

#include "Commands.h"
#include "Core/AssetList.h"
#include "Core/ProjectDocument.h"
#include "Core/TextHistory.h"
#include "Core/Theme.h"
#include "Panels/ActionsPage.h"
#include "Panels/Picker.h"
#include "Panels/PreferencesPanel.h"

#include <VizEngine/Core/FieldFile.h>

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Editor
{
	class ProjectSettingsWindow
	{
	public:
		std::function<void()> OnRenamed;  // The project has another name

		ProjectSettingsWindow();

		void AddCommands(std::vector<Command>& commands);

		/** Undo and Redo of the menu Edit belong to this window while it has the focus. */
		void ShareCommands(std::vector<Command>& commands);

		void SetPictures(PictureSource source) { m_Picker.GetPicture = std::move(source); }

		/** For ActionsPage (Chapter 73b). */
		void SetOpenCode(std::function<void(const std::string& file, int line)> open) { m_Actions.OpenCode = std::move(open); }

		/** All keys belong to this window now, and it has to be drawn all the time (Chapter 73b). */
		bool TakesInput() const { return m_Actions.TakesInput(); }

		/** From the asset browser. */
		void SetStartScene(const std::string& path);

		/** Another window has written something into the project file (Chapter 73c). */
		void TakeChange();

		/** In each frame, also while the window is closed. */
		void Draw(const Theme& theme);

	private:
		void Take();
		void Save();
		bool DrawField(const VizEngine::ComponentField& field);
		void DrawText(std::string& text);
		void DrawAssetField(std::string& path, AssetKind kind);
		void DrawFolder();
		void FindShared();

		TextHistory m_History;
		ProjectDocument m_Document;
		ActionsPage m_Actions{ m_History };  // Chapter 73b
		bool m_ShowsActions = false;         // In this frame
		VizEngine::FieldFile m_File{ {} };  // Only the description. ProjectDocument reads and writes
		PreferencesPanel m_Panel{ "Project Settings" };
		Picker m_Picker;

		bool m_IsOpen = false;
		bool m_WasOpen = false;
		bool m_HasFocus = false;
		double m_NextLook = 0.0;
		std::string m_Fault;
		std::vector<std::string> m_Shared;
		const Theme* m_Theme = nullptr;  // While it is drawn
	};
}
