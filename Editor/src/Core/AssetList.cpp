// Editor/src/Core/AssetList.cpp

#include "AssetList.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <sstream>
#include <utility>

namespace fs = std::filesystem;

namespace Editor
{
	using VizEngine::Assets;
	using VizEngine::Paths;

	// ----- IDs -----

	std::string GetFile(const std::string& id)
	{
		// A # can also be in the name of a folder. The parts of a model have only three beginnings
		for (const char* part : { "#mesh/", "#material/", "#texture/" })
		{
			if (const size_t place = id.rfind(part); place != std::string::npos)
				return id.substr(0, place);
		}
		return id;
	}

	std::string GetFolder(const std::string& id)
	{
		const std::string file = GetFile(id);
		const size_t slash = file.rfind('/');
		return slash != std::string::npos ? file.substr(0, slash) : "";
	}

	AssetKind GetAssetKind(const std::string& id)
	{
		if (id.starts_with("builtin/")) return AssetKind::Mesh;
		if (const std::string part = id.substr(GetFile(id).size()); !part.empty())
			return part.starts_with("#mesh") ? AssetKind::Mesh : part.starts_with("#material") ? AssetKind::Material : AssetKind::Texture;

		static constexpr std::pair<const char*, AssetKind> endings[] = {
			{ ".scene", AssetKind::Scene }, { ".prefab", AssetKind::Prefab }, { ".glb", AssetKind::Model }, { ".gltf", AssetKind::Model },
			{ ".material", AssetKind::Material }, { ".png", AssetKind::Texture }, { ".jpg", AssetKind::Texture }, { ".jpeg", AssetKind::Texture },
			{ ".tga", AssetKind::Texture }, { ".bmp", AssetKind::Texture },  // Chapter 72e
			{ ".hdr", AssetKind::Sky } };
		for (const auto& [ending, kind] : endings)
			if (id.ends_with(ending)) return kind;
		return AssetKind::Other;
	}

	const char* GetKindName(AssetKind kind)
	{
		static constexpr const char* names[] = { "Folder", "Scene", "Prefab", "Model", "Material", "Texture", "Sky", "Mesh", "File" };
		return names[static_cast<int>(kind)];
	}

	// ----- The files of the project -----

	ProjectFiles ListProject()
	{
		ProjectFiles files;
		files.Folders.push_back("assets");
		const fs::path root = Paths::Resolve("assets");
		std::error_code error;
		for (fs::recursive_directory_iterator i(root, fs::directory_options::skip_permission_denied, error), end; !error && i != end; i.increment(error))
		{
			std::error_code unknown;
			const bool isFolder = i->is_directory(unknown);
			if (!isFolder && !i->is_regular_file(unknown)) continue;
			// With / on every system
			(isFolder ? files.Folders : files.Files).push_back(Paths::Clean("assets/" + Paths::ToUtf8(i->path().lexically_relative(root))));
		}
		std::sort(files.Files.begin(), files.Files.end());
		std::sort(files.Folders.begin(), files.Folders.end());
		return files;
	}

	bool ProjectWatch::Update(double time)
	{
		if (!m_Scan.valid())
		{
			if (time >= m_NextScan)
				m_Scan = std::async(std::launch::async, ListProject);
			return false;
		}
		if (m_Scan.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
		ProjectFiles files = m_Scan.get();
		m_NextScan = time + 1.0;
		if (files == m_Files) return false;
		m_Files = std::move(files);
		return true;
	}

	void ProjectWatch::Refresh()
	{
		if (m_Scan.valid()) m_Scan.get();  // It has begun before the change
		m_Files = ListProject();
	}

	std::map<std::string, std::vector<std::string>> GetSubfolders(const ProjectFiles& files)
	{
		std::map<std::string, std::vector<std::string>> folders;
		for (const std::string& folder : files.Folders)
			folders[GetFolder(folder)].push_back(folder);
		return folders;
	}

	// ----- What somebody wants to see -----

	static std::string ToLower(std::string text)
	{
		for (char& letter : text)
			letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
		return text;
	}

	static bool HasWords(const std::string& name, const std::string& search)
	{
		std::istringstream words(ToLower(search));
		const std::string text = ToLower(name);
		for (std::string word; words >> word;)
			if (text.find(word) == std::string::npos) return false;
		return true;
	}

	std::vector<AssetItem> ListParts(const std::string& id)
	{
		std::vector<AssetItem> parts;
		const auto model = Assets::GetModel(id);
		if (!model) return parts;
		const auto add = [&](const std::string& part, const std::string& name)
		{
			const std::string whole = id + "#" + part;
			parts.push_back({ whole, GetAssetKind(whole), name.empty() ? part : name, true });
		};

		// A node has the name of a mesh. Without one, the number has to do
		std::vector<std::string> names(model->GetMeshCount());
		for (const VizEngine::Model::Node& node : model->GetNodes())
			for (size_t i = 0; i < node.MeshCount; i++) names[node.FirstMesh + i] = node.Name;
		for (size_t i = 0; i < model->GetMeshCount(); i++)
			add(model->GetMeshPart(i), names[i]);
		// The last material is only for meshes without one (Chapter 56b)
		size_t materials = model->GetMaterials().size();
		bool isLastUsed = false;
		for (size_t i = 0; i < model->GetMeshCount(); i++)
			isLastUsed |= model->GetMaterialForMesh(i) == model->GetMaterials().back();
		if (!isLastUsed) materials--;
		for (size_t i = 0; i < materials; i++)
			add("material/" + std::to_string(i), model->GetMaterials()[i]->Name);
		const auto& colors = model->GetTextures(VizEngine::TextureUse::Color);
		const auto& data = model->GetTextures(VizEngine::TextureUse::Data);
		for (size_t i = 0; i < std::max(colors.size(), data.size()); i++)
			if ((i < colors.size() && colors[i]) || (i < data.size() && data[i])) add("texture/" + std::to_string(i), "");
		return parts;
	}

	std::shared_ptr<VizEngine::Texture> GetModelTexture(const std::string& id)
	{
		const std::string file = GetFile(id);
		const auto model = Assets::GetModel(file);
		if (!model) return nullptr;
		// As it is in the memory. Assets::GetTexture() would show a pink one if there is none for this use
		for (const VizEngine::TextureUse use : { VizEngine::TextureUse::Color, VizEngine::TextureUse::Data })
		{
			const auto& textures = model->GetTextures(use);
			for (size_t i = 0; i < textures.size(); i++)
				if (textures[i] && id == file + "#texture/" + std::to_string(i)) return textures[i];
		}
		return nullptr;
	}

	std::vector<AssetItem> ListItems(const ProjectFiles& files, const AssetQuery& query)
	{
		std::vector<AssetItem> items;
		const bool isSearch = query.Search.find_first_not_of(' ') != std::string::npos;
		const auto add = [&](const std::string& path, AssetKind kind)
		{
			const std::string folder = GetFolder(path);
			const std::string name = path.substr(folder.empty() ? 0 : folder.size() + 1);
			if (isSearch ? !HasWords(name, query.Search) : folder != query.Folder && !query.AllFolders) return false;
			items.push_back({ path, kind, name });
			return true;
		};

		if (query.Kinds.empty())
			for (const std::string& folder : files.Folders) add(folder, AssetKind::Folder);
		for (const std::string& file : files.Files)
		{
			const AssetKind kind = GetAssetKind(file);
			const bool isWanted = kind == AssetKind::Other ? query.ShowOthers && query.Kinds.empty() : query.Kinds.empty() || query.Kinds.contains(kind);
			if (!isWanted || !add(file, kind) || !query.Open.contains(file)) continue;
			const std::vector<AssetItem> parts = ListParts(file);
			items.insert(items.end(), parts.begin(), parts.end());
		}
		return items;
	}
}
