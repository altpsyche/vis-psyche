// Editor/src/ExportWindow.h
// Chapter 73c: Export — makes a finished game out of the project, and shows what goes along.
// Chapter 73d: Pack Files — a choice between a pack and loose files.

#pragma once

#include "Commands.h"
#include "Core/GameExport.h"
#include "Core/Theme.h"
#include "Panels/FileDialog.h"
#include "Panels/Picker.h"

#include <spdlog/logger.h>

#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace Editor
{
	class ExportWindow
	{
	public:
		std::function<BuildOptions()> GetBuildOptions;
		std::function<size_t()> CountUnsaved;
		std::function<void()> Save;                             // The scene and the materials
		std::function<void(const std::string& path)> ShowAsset;
		std::function<void()> OnSettings;                       // We have changed the project file
		std::function<void(const std::filesystem::path& file)> ShowPack;  // Chapter 73d

		ExportWindow();

		void AddCommands(std::vector<Command>& commands);
		void SetPictures(PictureSource source) { m_Picker.GetPicture = std::move(source); }

		/** In each frame, also while the window is closed. */
		void Draw(const Theme& theme);

		bool IsWorking() const { return m_Export.IsWorking() || (m_IsOpen && m_Folders.IsReading()); }

	private:
		void Start(bool runsAfterwards);
		void Update();
		void LoadOptions();
		void SaveOptions();
		void WriteSettings();
		void DrawOptions(const Theme& theme);
		void DrawAlways();
		void DrawFiles(const Theme& theme);
		void DrawResult(const Theme& theme);

		ExportOptions m_Options;
		ExportSettings m_Settings;
		GameExport m_Export;
		std::shared_ptr<spdlog::logger> m_Log;
		std::string m_Fault;           // Why the project cannot be exported
		std::string m_Message;         // After the last export, if something has failed
		bool m_RunsAfterwards = false;

		bool m_IsOpen = false;
		bool m_IsNew = false;
		FileDialog m_Folders;
		Picker m_Picker;

		std::vector<ExportFile> m_Files;
		double m_NextList = 0.0;
		std::future<std::vector<ExportFile>> m_Listing;  // Its destructor waits for the thread, so it comes last
	};
}
