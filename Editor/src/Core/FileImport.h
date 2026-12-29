// Editor/src/Core/FileImport.h
// Chapter 72e: Importing Files — what belongs to a file from outside, where each part goes, and copying all of it.
// Chapter 72f: File Dialog — files whose place is known.

#pragma once

#include "AssetFiles.h"
#include "AssetList.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <future>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Editor
{
	/** What is at the place where the file goes. */
	enum class ImportState { New, Same, Other, Missing };  // Missing: somebody needs it, but it is not where it should be
	enum class ImportChoice { Import, KeepBoth, Skip };    // Import takes the place of another one

	struct ImportFile
	{
		std::string From;  // Such as "/home/me/chair.gltf"
		std::string To;    // Such as "assets/models/chair/chair.gltf"
		std::string Root;  // The folder "assets" of the project that it comes from. Empty: from no project
		std::uintmax_t Size = 0;
		ImportState State = ImportState::New;
		ImportChoice Choice = ImportChoice::Import;
		bool IsDropped = false;  // By the user. Otherwise somebody needs it, or it was in a folder
		bool IsNeeded = false;
		bool IsRenamed = false;  // Its own name is not possible in a project
		bool IsUnsaved = false;  // The one in the project has values that nobody has saved
	};

	struct ImportRequest
	{
		std::vector<std::string> Paths;    // Files and folders
		std::string Folder = "assets";
		bool OwnFolder = true;             // For a model of several files
		std::set<std::string> Unsaved;     // Paths in the project
		std::map<std::string, std::string> Places;  // Where files already went, by where they came from (Chapter 72f)
	};

	struct ImportPlan
	{
		std::string Fault;
		std::vector<ImportFile> Files;

		/** Where each file goes with the choices of now. */
		std::vector<std::string> GetTargets() const;
		size_t Count(ImportState state) const;
	};

	/** The ID of a file that is already in this project, or an empty text. */
	std::string GetProjectPath(const std::string& path);

	/** Finds everything that belongs to the files. Copies nothing. Can run in any thread. @param isStopped Then the result has no meaning */
	ImportPlan PlanImport(const ImportRequest& request, const std::atomic<bool>& isStopped);

	/** Copies in a thread. Until Finish(), the project has no new file and no changed one. */
	class ImportCopy
	{
	public:
		~ImportCopy();

		void Start(const ImportPlan& plan);
		void Stop() { m_IsStopped = true; }  // It ends after the file that it is copying

		bool IsRunning() const { return m_Result.valid(); }
		bool IsReady() const;
		float GetProgress() const { return m_Size > 0 ? static_cast<float>(m_Done) / static_cast<float>(m_Size) : 1.0f; }

		/** Gives the new files their names. Those that they replace go into the trash. @return What went wrong, or an empty text */
		std::string Finish();

		/** After Finish(): what the user has dropped, also if it was in the project already. */
		const std::vector<std::string>& GetDropped() const { return m_Dropped; }

	private:
		struct Copied
		{
			std::filesystem::path Temporary;
			std::string Target;
			bool IsDropped = false;
		};
		struct Result
		{
			std::string Fault;
			std::vector<Copied> Files;
			std::vector<std::filesystem::path> Folders;  // New ones. The deepest come last
		};
		Result Copy(const ImportPlan& plan);

		std::vector<std::string> m_Dropped;
		std::atomic<bool> m_IsStopped = false;
		std::atomic<std::uintmax_t> m_Done = 0;
		std::uintmax_t m_Size = 0;
		std::future<Result> m_Result;
	};
}
