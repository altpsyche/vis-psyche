// Editor/src/Panels/FileDialog.h
// Chapter 72f: File Dialog — chooses files and folders of the computer.
// Chapter 72i: Creating and Opening Projects — OpenForFolder.

#pragma once

#include "Core/FolderList.h"
#include "Core/Theme.h"

#include <VizEngine/Core/FieldFile.h>

#include <filesystem>
#include <functional>
#include <future>
#include <set>
#include <string>
#include <vector>

struct ImGuiMultiSelectIO;

namespace Editor
{
	/** Knows nothing about what happens with the files. */
	class FileDialog
	{
	public:
		struct Kind
		{
			std::string Name;
			std::function<bool(const std::string& name)> IsPossible;  // Empty: every file
		};

		/** @param file For the last folder, in the folder of the user */
		explicit FileDialog(std::filesystem::path file) : m_File(std::move(file)) {}

		/** @param kinds The first one is chosen */
		void Open(const std::string& title, const std::string& button, std::vector<Kind> kinds);

		/** The user chooses one folder, and sees no files (Chapter 72i). @param folder Where it begins, if it is there */
		void OpenForFolder(const std::string& title, const std::string& button, const std::string& folder);

		/** In each frame. @return True once, when the user has chosen something. See GetPaths() */
		bool Draw(const Theme& theme);
		const std::vector<std::string>& GetPaths() const { return m_Paths; }
		bool IsReading() const { return m_IsOpen && (m_IsListOld || m_Reading.valid()); }

	private:
		// What stays for the next time
		struct Kept
		{
			std::string Folder;
			std::vector<std::string> Last;  // Folders that something was chosen in
			bool ShowHidden = false;
		};
		static void Describe(VizEngine::FieldFile& file, Kept& kept);

		void Go(const std::string& folder);
		void Read();
		void Filter();
		void DrawWay();
		void DrawPlaces();
		void DrawEntries(const Theme& theme);
		void ApplyRequests(const ImGuiMultiSelectIO& io);
		void Finish(std::vector<std::string> paths);

		std::filesystem::path m_File;
		Kept m_Kept;
		std::string m_Title;
		std::string m_Button;
		std::vector<Kind> m_Kinds;
		size_t m_Kind = 0;
		bool m_WantsFolder = false;    // Chapter 72i
		bool m_IsOpen = false;
		bool m_IsNew = false;

		std::vector<FolderPlace> m_Places;
		std::string m_Typed;           // The path on top
		std::string m_Search;
		std::string m_Above;           // The folder that we came from, when we go up
		FolderContents m_Contents;
		std::vector<FolderEntry> m_Visible;
		std::set<std::string> m_Selected;
		FolderOrder m_Order = FolderOrder::Name;
		bool m_IsBackwards = false;
		bool m_IsListOld = false;
		std::vector<std::string> m_Paths;
		std::function<void()> m_Next;  // After the list, because it can change it

		std::future<FolderContents> m_Reading;
	};
}
