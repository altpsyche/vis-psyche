// Editor/src/PackWindow.h
// Chapter 73d: Pack Files — what is inside of a pack, and a way to take files out.

#pragma once

#include "Commands.h"
#include "Core/Theme.h"
#include "Panels/FileDialog.h"

#include <VizEngine/Core/PackFile.h>

#include <atomic>
#include <filesystem>
#include <future>
#include <set>
#include <string>
#include <vector>

struct ImGuiMultiSelectIO;

namespace Editor
{
	class PackWindow
	{
	public:
		PackWindow();
		~PackWindow() { m_IsStopped = true; }

		void AddCommands(std::vector<Command>& commands);
		void Open(const std::filesystem::path& file);

		/** In each frame, also while the window is closed. */
		void Draw(const Theme& theme);

		bool IsWorking() const { return m_Checking.valid() || m_Taking.valid() || m_Files.IsReading() || m_Folders.IsReading(); }

	private:
		void Update();
		void Filter();
		void DrawFiles(const Theme& theme);
		void DrawActions(const Theme& theme);
		void ApplyRequests(const ImGuiMultiSelectIO& io);

		VizEngine::PackFile m_Pack;
		std::string m_Fault;
		std::string m_Message;
		std::set<std::string> m_Damaged;

		std::string m_Search;
		int m_Column = 0;
		bool m_IsBackwards = false;
		std::vector<const VizEngine::PackEntry*> m_Visible;
		std::set<std::string> m_Selected;

		bool m_IsOpen = false;
		bool m_IsNew = false;
		FileDialog m_Files;
		FileDialog m_Folders;

		std::atomic<bool> m_IsStopped = false;
		std::future<std::set<std::string>> m_Checking;  // Their destructors wait for the threads, so they come last
		std::future<std::string> m_Taking;
	};
}
