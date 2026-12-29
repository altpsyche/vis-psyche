// Editor/src/Core/AssetList.h
// Chapter 72: Asset Browser — all files of the project, what they are, and a list of those that somebody wants to see.
// Chapter 72c: Thumbnails — GetModelTexture.
// Chapter 72d: Changing Files — a list from all folders, and names without a file.

#pragma once

#include <future>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace VizEngine { class Texture; }

namespace Editor
{
	enum class AssetKind { Folder, Scene, Prefab, Model, Material, Texture, Sky, Mesh, Other };

	/** Only from the text of the ID. A mesh is a part of a model or a shape of the engine. */
	AssetKind GetAssetKind(const std::string& id);
	const char* GetKindName(AssetKind kind);

	/** "assets/models" for "assets/models/Duck.glb", and also for a part of it. Empty for "assets". */
	std::string GetFolder(const std::string& id);
	/** The file with the part. For a file, the ID itself. */
	std::string GetFile(const std::string& id);

	struct ProjectFiles
	{
		std::vector<std::string> Files;    // In the order of the alphabet
		std::vector<std::string> Folders;  // With "assets"

		bool operator==(const ProjectFiles&) const = default;
	};

	/** Looks at the whole folder of the project: about 1 ms for 300 files, 45 ms for 36,000. */
	ProjectFiles ListProject();

	/** Reads the folder again and again, in a thread of its own. */
	class ProjectWatch
	{
	public:
		/** Once per frame while somebody is interested. @return True if there are other files now */
		bool Update(double time);
		void Refresh();  // At once, after our own changes (Chapter 72d)

		const ProjectFiles& Get() const { return m_Files; }

	private:
		ProjectFiles m_Files;
		std::future<ProjectFiles> m_Scan;  // Its destructor waits for the thread
		double m_NextScan = 0.0;
	};

	struct AssetItem
	{
		std::string ID;
		AssetKind Kind = AssetKind::Other;
		std::string Name;
		bool IsPart = false;
		bool IsMissing = false;  // Somebody uses this name, but there is no file (Chapter 72d)
	};

	struct AssetQuery
	{
		std::string Folder = "assets";
		std::string Search;             // Words that the name has to contain. Not empty: in all folders
		std::set<AssetKind> Kinds;      // Empty: all
		bool ShowOthers = false;        // Files that the engine does not know
		bool AllFolders = false;        // As in a search (Chapter 72d)
		std::set<std::string> Open;     // Models whose parts are in the list too. This loads them
	};

	/** First the folders, then the files. */
	std::vector<AssetItem> ListItems(const ProjectFiles& files, const AssetQuery& query);

	/** The meshes, materials and textures of a model. */
	std::vector<AssetItem> ListParts(const std::string& model);

	/** The texture of an ID such as "assets/a.glb#texture/2", also for looking at it only (Chapter 72c). Null if there is none. */
	std::shared_ptr<VizEngine::Texture> GetModelTexture(const std::string& id);

	/** For the tree: the folders in each folder. */
	std::map<std::string, std::vector<std::string>> GetSubfolders(const ProjectFiles& files);
}
