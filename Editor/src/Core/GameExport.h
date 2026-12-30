// Editor/src/Core/GameExport.h
// Chapter 73c: Export — builds the game for players, and makes a folder that runs on other computers.
// Chapter 73d: Pack Files — all files of the game in one.
// Chapter 73e: Versions and Tools — on Windows, the runtime of Visual C++ comes along.

#pragma once

#include "ExportFiles.h"
#include "GameBuild.h"
#include "Programs.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace Editor
{
	/** What each user chooses. */
	struct ExportOptions
	{
		enum KindChoice { Release, Test, Debug };

		int Kind = Release;
		std::string Folder;  // The folder of the game is made in it. Empty: build/export/<kind> in the project
		bool Zip = false;
		bool Pack = true;    // All files in one, instead of the folders "assets" and "engine" (Chapter 73d)
	};
	const char* GetExportName(int kind);

	/** Where the folder of the game is made, as a complete path. */
	std::filesystem::path GetExportFolder(const ExportOptions& options);

	/**
	 * An export replaces the one before it. Nothing else may be deleted.
	 * @return Why this folder cannot become the folder of the game, or an empty text
	 */
	std::string CheckExportFolder(const std::filesystem::path& folder);

	enum class ExportState { None, Building, Copying, Zipping, Done, Failed };

	struct ExportResult
	{
		std::filesystem::path Folder;
		std::filesystem::path Program;
		std::filesystem::path Zip;
		std::filesystem::path Pack;  // Empty: the files are loose (Chapter 73d)
		std::uintmax_t Size = 0;
		std::string Needs;  // See GetNeededLibraries()
		std::string Fault;
		std::vector<std::string> Warnings;
	};

	class GameExport
	{
	public:
		std::function<void(BuildLevel level, const std::string& line)> OnLine;

		/** @param package See FindPackage() */
		explicit GameExport(std::filesystem::path package) : m_Package(std::move(package)) {}
		~GameExport() { Stop(); }

		/** Why the open project cannot be exported at all, or an empty text. */
		std::string CheckProject() const;

		/** @param build Compiler and arguments for CMake come from there */
		void Start(const ExportOptions& options, const BuildOptions& build);
		void Stop();

		/** In each frame. */
		void Update();

		ExportState GetState() const { return m_State; }
		bool IsWorking() const { return m_State == ExportState::Building || m_State == ExportState::Copying || m_State == ExportState::Zipping; }
		float GetProgress() const;
		const ExportResult& GetResult() const { return m_Result; }

	private:
		struct Job;  // Everything that the thread needs

		void OnBuilt();
		void OnCopied();
		void Say(BuildLevel level, const std::string& line) const { if (OnLine) OnLine(level, line); }
		void End(const std::string& fault);

		std::filesystem::path m_Package;
		ExportOptions m_Options;
		ExportState m_State = ExportState::None;
		ExportResult m_Result;

		std::unique_ptr<GameBuild> m_Build;
		Process m_Zip;
		std::string m_ZipOutput;

		std::atomic<bool> m_IsStopped = false;
		std::atomic<float> m_Copied = 0.0f;
		std::future<ExportResult> m_Copy;  // Its destructor waits for the thread, so it comes last
	};
}
