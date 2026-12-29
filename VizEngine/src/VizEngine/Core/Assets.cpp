#include "Assets.h"
#include "VizEngine/Core/FileWatch.h"
#include "VizEngine/Core/JsonFiles.h"
#include "VizEngine/Core/MaterialFile.h"
#include "VizEngine/Core/Paths.h"
#include "VizEngine/Log.h"
#include "VizEngine/OpenGL/CubemapUtils.h"

#include <charconv>
#include <cmath>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace VizEngine
{
	static std::map<std::string, std::shared_ptr<Model>> s_Models;      // nullptr for a file that failed
	static std::map<std::string, std::shared_ptr<Mesh>> s_Meshes;       // Shapes and pink cubes. A model owns its meshes
	static std::map<std::string, std::shared_ptr<Material>> s_Materials;  // Files, and pink ones
	static std::map<std::pair<std::string, TextureUse>, std::shared_ptr<Texture>> s_Textures;  // The same
	static std::map<std::string, std::shared_ptr<Sky>> s_Skies;         // The same (Chapter 58b)
	static std::set<std::string> s_MissingSkies;                        // Those that are pink

	static std::map<std::string, std::shared_ptr<const Prefab>> s_Prefabs;  // Also missing ones (Chapter 60)

	// What the materials of a file were when we read or wrote it for the last time (Chapter 70c)
	static std::map<std::string, json> s_SavedMaterials;
	static void RememberMaterials(const std::string& path);

	// The files behind s_Materials, s_Textures and s_Prefabs (Chapter 57)
	struct WatchedFile
	{
		FileWatch Watch;
		bool IsBroken = false;
	};
	static std::map<std::string, WatchedFile> s_Files;

	// Before the file is read, see FileWatch::Add()
	static WatchedFile& Watch(const std::string& path)
	{
		const auto [entry, isNew] = s_Files.try_emplace(path);
		if (isNew)
			entry->second.Watch.Add(Paths::Resolve(path));
		return entry->second;
	}

	// =========================================================================
	// IDs
	// =========================================================================

	struct Shape
	{
		std::string Name;
		std::vector<float> Numbers;
	};

	// "builtin/plane/20/5". Numbers that are missing at the end get their defaults
	static std::optional<Shape> ParseShape(const std::string& id)
	{
		static const std::map<std::string, std::vector<float>> defaults = {
			{ "cube", {} }, { "pyramid", {} }, { "plane", { 1.0f, 1.0f } }, { "sphere", { 1.0f, 32.0f } }
		};

		const std::string text = id.substr(std::string("builtin/").size());
		size_t slash = text.find('/');
		const auto known = defaults.find(text.substr(0, slash));
		if (known == defaults.end()) return {};

		Shape shape{ known->first, known->second };
		for (size_t i = 0; slash != std::string::npos; i++)
		{
			const size_t begin = slash + 1;
			slash = text.find('/', begin);
			const char* end = text.data() + (slash == std::string::npos ? text.size() : slash);

			// Unlike std::stof(), from_chars() reads a point as a point in every country
			float number = 0.0f;
			const auto result = std::from_chars(text.data() + begin, end, number);
			if (result.ec != std::errc() || result.ptr != end || !std::isfinite(number) || number <= 0.0f)
				return {};
			if (i >= shape.Numbers.size()) return {};
			shape.Numbers[i] = number;
		}

		// The segments of a sphere: a whole number, and not one that fills the memory
		if (shape.Name == "sphere")
		{
			const float segments = shape.Numbers[1];
			if (segments != std::floor(segments) || segments < 3.0f || segments > 1024.0f) return {};
		}
		return shape;
	}

	// "assets/Duck.glb#mesh/0" becomes "assets/Duck.glb" and "mesh/0".
	// A file name can have a # too, so look at what comes after it
	static std::pair<std::string, std::string> Split(const std::string& id)
	{
		const size_t hash = id.rfind('#');
		if (hash != std::string::npos &&
			(id.compare(hash, 6, "#mesh/") == 0 || id.compare(hash, 10, "#material/") == 0 ||
				id.compare(hash, 9, "#texture/") == 0))
		{
			return { id.substr(0, hash), id.substr(hash + 1) };
		}
		return { id, "" };
	}

	std::string Assets::CleanID(const std::string& id)
	{
		if (id.starts_with("builtin/"))
		{
			const auto shape = ParseShape(id);
			if (!shape) return "";

			std::string clean = "builtin/" + shape->Name;
			for (float number : shape->Numbers)
			{
				char digits[32];
				clean += "/" + std::string(digits, std::to_chars(digits, digits + sizeof(digits), number).ptr);
			}
			return clean;
		}

		const auto [file, part] = Split(id);
		const std::string path = Paths::Clean(file);
		return path.empty() || part.empty() ? path : path + "#" + part;
	}

	// =========================================================================
	// Loading
	// =========================================================================

	std::shared_ptr<Model> Assets::GetModel(const std::string& path)
	{
		const std::string clean = CleanID(path);
		const std::string key = clean.empty() ? path : clean;
		const auto known = s_Models.find(key);
		if (known != s_Models.end())
			return known->second;

		// Also remember a failure, or the next call would read the file and fill the log again
		return s_Models[key] = Model::LoadFromFile(key);
	}

	std::shared_ptr<Mesh> Assets::GetMesh(const std::string& id)
	{
		const std::string clean = CleanID(id);
		const std::string key = clean.empty() ? id : clean;
		const auto known = s_Meshes.find(key);
		if (known != s_Meshes.end())
			return known->second;

		if (clean.starts_with("builtin/"))
		{
			const Shape shape = *ParseShape(clean);
			auto& mesh = s_Meshes[clean];
			if (shape.Name == "cube") mesh = Mesh::CreateCube();
			if (shape.Name == "pyramid") mesh = Mesh::CreatePyramid();
			if (shape.Name == "plane") mesh = Mesh::CreatePlane(shape.Numbers[0], shape.Numbers[1]);
			if (shape.Name == "sphere") mesh = Mesh::CreateSphere(shape.Numbers[0], static_cast<int>(shape.Numbers[1]));
			return mesh;
		}

		const auto [file, part] = Split(clean);
		if (!part.empty())
		{
			if (const auto model = GetModel(file))
			{
				for (size_t i = 0; i < model->GetMeshCount(); i++)
				{
					if (model->GetMeshPart(i) == part)
						return model->GetMeshes()[i];
				}
			}
		}

		// As for textures: one per ID, so that FindID() still knows what is missing (Chapter 59)
		VP_CORE_ERROR("There is no mesh \"{}\", it will be a pink cube", id);
		std::shared_ptr<Mesh> cube = Mesh::CreateCube();
		cube->MarkAsMissing();
		return s_Meshes[key] = cube;
	}

	std::shared_ptr<Material> Assets::GetMaterial(const std::string& id)
	{
		const std::string clean = CleanID(id);
		const std::string key = clean.empty() ? id : clean;
		const auto known = s_Materials.find(key);
		if (known != s_Materials.end())
			return known->second;

		auto material = std::make_shared<Material>();
		const auto [file, part] = Split(key);
		if (part.empty())
		{
			WatchedFile& watched = Watch(file);
			if (LoadMaterial(Paths::Resolve(file), *material))
			{
				s_Materials[key] = material;
				RememberMaterials(key);
				return material;
			}
			watched.IsBroken = true;
		}
		else if (const auto model = GetModel(file))
		{
			const auto& materials = model->GetMaterials();
			for (size_t i = 0; i < materials.size(); i++)
			{
				if (part == "material/" + std::to_string(i))
					return materials[i];
			}
		}

		// As for textures: one pink material per ID
		VP_CORE_ERROR("There is no material \"{}\", it will be pink", id);
		material->Name = key;
		material->BaseColor = glm::vec4(1.0f, 0.0f, 1.0f, 1.0f);
		return s_Materials[key] = material;
	}

	bool Assets::SaveMaterial(const std::shared_ptr<Material>& material, const std::string& path)
	{
		const std::string clean = CleanID(path);
		if (clean.empty() || !VizEngine::SaveMaterial(Paths::Resolve(clean), *material))
			return false;

		// From now on, this file is where the material comes from
		std::erase_if(s_Materials, [&](const auto& entry) { return entry.second == material; });
		s_Materials[clean] = material;

		// We know what is in it, so start again with the time it has now (Chapter 57)
		s_Files.erase(clean);
		Watch(clean);
		RememberMaterials(clean);
		return true;
	}

	std::shared_ptr<Texture> Assets::GetTexture(const std::string& id, TextureUse use)
	{
		const std::string clean = CleanID(id);
		const std::pair key{ clean.empty() ? id : clean, use };
		const auto known = s_Textures.find(key);
		if (known != s_Textures.end())
			return known->second;

		std::shared_ptr<Texture> texture;
		const auto [file, part] = Split(key.first);
		if (part.empty())
		{
			WatchedFile& watched = Watch(file);
			texture = Texture::LoadFile(file, use);
			watched.IsBroken = !texture;
		}
		else if (const auto model = GetModel(file))
		{
			const auto& textures = model->GetTextures(use);
			for (size_t i = 0; i < textures.size(); i++)
			{
				if (textures[i] && part == "texture/" + std::to_string(i))
					return textures[i];
			}
		}

		// One pink texture per ID, not one for all: FindID() must still know what is missing
		if (!texture)
		{
			VP_CORE_ERROR("There is no texture \"{}\", it will be pink", id);
			const unsigned char pink[] = { 255, 0, 255 };
			texture = std::make_shared<Texture>(pink, 1, 1, 3, use);
			texture->SetName(key.first);
		}
		return s_Textures[key] = texture;
	}

	std::shared_ptr<Sky> Assets::GetSky(const std::string& id)
	{
		if (id.empty()) return nullptr;

		const std::string clean = CleanID(id);
		const std::string key = clean.empty() ? id : clean;
		const auto known = s_Skies.find(key);
		if (known != s_Skies.end())
			return known->second;

		auto photo = Texture::LoadHDR(key);
		if (!photo)
		{
			VP_CORE_ERROR("There is no sky \"{}\", it will be pink", id);
			s_MissingSkies.insert(key);
			const unsigned char pink[] = { 255, 0, 255 };
			photo = std::make_shared<Texture>(pink, 1, 1, 3, TextureUse::Color);
		}

		// The photo is not needed any more after this. One of 2048 x 1024 pixels takes 12 MB on the GPU
		const auto cubemap = CubemapUtils::EquirectangularToCubemap(photo, 512);
		return s_Skies[key] = cubemap ? std::make_shared<Sky>(cubemap) : nullptr;
	}

	// Everything that contains it gets a new object too, with its old text and the new contents inside (Chapter 60b)
	static void SetPrefab(const std::shared_ptr<const Prefab>& prefab)
	{
		s_Prefabs[prefab->Path] = prefab;
		for (const auto& [path, other] : s_Prefabs)
		{
			if (!other->Nested.contains(prefab->Path)) continue;
			auto connected = std::make_shared<Prefab>(*other);
			if (ConnectPrefab(*connected)) SetPrefab(connected);
		}
	}

	std::shared_ptr<const Prefab> Assets::GetPrefab(const std::string& path)
	{
		const std::string clean = CleanID(path);
		const auto known = s_Prefabs.find(clean.empty() ? path : clean);
		return known != s_Prefabs.end() ? known->second : LoadPrefab(path);
	}

	std::shared_ptr<const Prefab> Assets::LoadPrefab(const std::string& path)
	{
		const std::string clean = CleanID(path);
		const std::string key = clean.empty() ? path : clean;
		s_Files.erase(key);
		WatchedFile& watched = Watch(key);

		// Until it is read, it counts as missing. Otherwise a circle would never end (Chapter 60b)
		Prefab missing;
		missing.Path = key;
		missing.IsMissing = true;
		s_Prefabs.try_emplace(key, std::make_shared<Prefab>(missing));

		auto prefab = std::make_shared<Prefab>();
		prefab->Path = key;
		watched.IsBroken = !ReadPrefab(Paths::Resolve(key), *prefab);
		if (watched.IsBroken) *prefab = missing;
		SetPrefab(prefab);
		RememberMaterials(key);
		return prefab;
	}

	// =========================================================================
	// Changed materials (Chapter 70c)
	// =========================================================================

	// One for a material file, all that are inside for a prefab
	static std::vector<std::shared_ptr<Material>> FindMaterials(const std::string& path)
	{
		if (const auto prefab = s_Prefabs.find(path); prefab != s_Prefabs.end()) return prefab->second->Materials;
		if (const auto material = s_Materials.find(path); material != s_Materials.end()) return { material->second };
		return {};
	}

	static json WriteMaterials(const std::string& path)
	{
		json list = json::array();
		for (const auto& material : FindMaterials(path)) list.push_back(WriteMaterial(*material));
		return list;
	}

	static void ReadMaterials(const std::string& path, const json& list)
	{
		const auto materials = FindMaterials(path);
		for (size_t i = 0; i < materials.size() && i < list.size(); i++)
		{
			Material material;  // A new one, because a texture that is not in the text is no texture
			material.Name = materials[i]->Name;
			ReadMaterial(list[i], path, material);
			*materials[i] = std::move(material);
		}
	}

	static void RememberMaterials(const std::string& path)
	{
		s_SavedMaterials[path] = WriteMaterials(path);
	}

	static bool HasChangedMaterials(const std::string& path)
	{
		const auto saved = s_SavedMaterials.find(path);
		return saved != s_SavedMaterials.end() && saved->second != WriteMaterials(path);
	}

	std::vector<std::string> Assets::GetChangedMaterials()
	{
		std::vector<std::string> paths;
		for (const auto& [path, saved] : s_SavedMaterials)
			if (HasChangedMaterials(path)) paths.push_back(path);
		return paths;
	}

	bool Assets::SaveMaterials(const std::string& path)
	{
		if (!HasChangedMaterials(path)) return true;
		const bool isPrefab = s_Prefabs.contains(path);
		json root;
		std::ifstream stream(Paths::Resolve(path));
		if (isPrefab ? !ReadRoot(Paths::Resolve(path), root) : (root = json::parse(stream, nullptr, false)).is_discarded())
		{
			VP_CORE_ERROR("{} cannot be read, so its materials are not saved", path);
			return false;
		}
		stream.close();

		// Only the values that have changed. Somebody can have written the rest by hand
		const json& saved = s_SavedMaterials[path];
		const json now = WriteMaterials(path);
		for (size_t i = 0; i < now.size(); i++)
		{
			if (now[i] == saved[i]) continue;
			json* entry = !isPrefab ? &root : root["Materials"].is_array() && i < root["Materials"].size() ? &root["Materials"][i] : nullptr;
			if (!entry || !entry->is_object())
			{
				VP_CORE_ERROR("{} does not have the materials any more that it had when it was loaded", path);
				return false;
			}
			for (const auto& [key, value] : now[i].items())
				if (value != saved[i].value(key, json())) (*entry)[key] = value;
			for (const auto& [key, value] : saved[i].items())
				if (!now[i].contains(key)) entry->erase(key);  // A texture that is gone
		}
		if (!WriteJson(Paths::Resolve(path), root)) return false;
		s_Files.erase(path);  // We know what is in it (Chapter 56b)
		Watch(path);
		RememberMaterials(path);
		return true;
	}

	void Assets::RevertMaterials(const std::string& path)
	{
		if (HasChangedMaterials(path)) ReadMaterials(path, s_SavedMaterials[path]);
	}

	std::string Assets::WriteChangedMaterials()
	{
		json root = json::object();
		for (const std::string& path : GetChangedMaterials()) root[path] = WriteMaterials(path);
		return root.empty() ? "" : root.dump();
	}

	std::map<std::string, std::string> Assets::GetMaterialTexts()
	{
		std::map<std::string, std::string> texts;
		for (const auto& [path, saved] : s_SavedMaterials) texts[path] = json({ { path, WriteMaterials(path) } }).dump();
		return texts;
	}

	void Assets::ReadChangedMaterials(const std::string& text)
	{
		const json root = json::parse(text, nullptr, false);
		if (!root.is_object()) return;
		for (const auto& [path, list] : root.items())
		{
			// They have to be loaded first
			if (path.ends_with(".prefab")) GetPrefab(path);
			else GetMaterial(path);
			if (list.is_array()) ReadMaterials(path, list);
		}
	}

	// =========================================================================
	// Reloading (Chapter 57)
	// =========================================================================

	void Assets::ReloadChanged()
	{
		for (auto& [path, file] : s_Files)
		{
			if (!file.Watch.HasChanged()) continue;
			file.IsBroken = false;

			// Load completely, then replace the contents. Everybody keeps the same pointer.
			// Up to two textures: one as color and one as data
			for (auto& [key, texture] : s_Textures)
			{
				if (key.first != path) continue;
				if (const auto loaded = Texture::LoadFile(path, key.second))
					*texture = std::move(*loaded);
				else
					file.IsBroken = true;
			}

			const auto material = s_Materials.find(path);
			if (material != s_Materials.end())
			{
				Material loaded;
				if (!LoadMaterial(Paths::Resolve(path), loaded))
					file.IsBroken = true;
				else if (HasChangedMaterials(path))
				{
					// Chapter 70c
					s_SavedMaterials[path] = json::array({ WriteMaterial(loaded) });
					VP_CORE_WARN("Another program has written {}. Your unsaved values stay", path);
					continue;
				}
				else
				{
					*material->second = std::move(loaded);
					RememberMaterials(path);
				}
			}

			// A new object: what a copy has of its own is what differs from the old contents (Chapter 60)
			if (s_Prefabs.contains(path))
			{
				if (HasChangedMaterials(path))
					VP_CORE_WARN("Another program has written {}. The unsaved values of its materials are lost", path);
				auto loaded = std::make_shared<Prefab>();
				loaded->Path = path;
				if (ReadPrefab(Paths::Resolve(path), *loaded))
				{
					SetPrefab(loaded);
					RememberMaterials(path);
				}
				else
					file.IsBroken = true;
			}

			if (file.IsBroken)
				VP_CORE_WARN("{} keeps its old version", path);
			else
				VP_CORE_INFO("Reloaded {}", path);
		}
	}

	std::set<std::string> Assets::GetBrokenFiles()
	{
		std::set<std::string> files = s_MissingSkies;  // Chapter 58b
		for (const auto& [path, file] : s_Files)
		{
			if (file.IsBroken) files.insert(path);
		}
		for (const auto& [id, mesh] : s_Meshes)  // Chapter 59
		{
			if (mesh->IsMissing() && mesh.use_count() > 1) files.insert(id);
		}
		return files;
	}

	// =========================================================================
	// What is there?
	// =========================================================================

	std::string Assets::FindID(const std::shared_ptr<Mesh>& mesh)
	{
		if (!mesh) return "";
		for (const auto& [id, shape] : s_Meshes)
		{
			if (shape == mesh) return id;
		}
		for (const auto& [path, model] : s_Models)
		{
			for (size_t i = 0; model && i < model->GetMeshCount(); i++)
			{
				if (model->GetMeshes()[i] == mesh) return path + "#" + model->GetMeshPart(i);
			}
		}
		return "";
	}

	std::string Assets::FindID(const std::shared_ptr<Material>& material)
	{
		if (!material) return "";
		for (const auto& [id, loaded] : s_Materials)
		{
			if (loaded == material) return id;
		}
		for (const auto& [path, model] : s_Models)
		{
			for (size_t i = 0; model && i < model->GetMaterials().size(); i++)
			{
				if (model->GetMaterials()[i] == material) return path + "#material/" + std::to_string(i);
			}
		}
		return "";
	}

	std::string Assets::FindID(const std::shared_ptr<Texture>& texture)
	{
		if (!texture) return "";
		for (const auto& [key, loaded] : s_Textures)
		{
			if (loaded == texture) return key.first;
		}
		for (const auto& [path, model] : s_Models)
		{
			if (!model) continue;
			for (TextureUse use : { TextureUse::Color, TextureUse::Data })
			{
				const auto& textures = model->GetTextures(use);
				for (size_t i = 0; i < textures.size(); i++)
				{
					if (textures[i] == texture) return path + "#texture/" + std::to_string(i);
				}
			}
		}
		return "";
	}

	std::string Assets::FindID(const std::shared_ptr<Sky>& sky)
	{
		if (!sky) return "";
		for (const auto& [id, loaded] : s_Skies)
		{
			if (loaded == sky) return id;
		}
		return "";
	}

	std::string Assets::FindID(const std::shared_ptr<const Prefab>& prefab)
	{
		return prefab ? prefab->Path : "";
	}

	// One pointer is ours. The model does not know who has a pointer to it, only who uses its parts
	static long CountUsers(const std::shared_ptr<Model>& model)
	{
		return model.use_count() - 1 + model->CountPartUsers();
	}

	std::vector<Assets::Entry> Assets::GetList()
	{
		std::vector<Entry> list;
		for (const auto& [id, model] : s_Models)
		{
			if (model) list.push_back({ id, CountUsers(model) });
		}
		for (const auto& [id, mesh] : s_Meshes)
			list.push_back({ id, mesh.use_count() - 1 });
		for (const auto& [id, material] : s_Materials)
			list.push_back({ id, material.use_count() - 1 });
		for (const auto& [key, texture] : s_Textures)
			list.push_back({ key.first, texture.use_count() - 1 });
		for (const auto& [id, sky] : s_Skies)
		{
			if (sky) list.push_back({ id, sky.use_count() - 1 });
		}
		for (const auto& [id, prefab] : s_Prefabs)
			list.push_back({ id, prefab.use_count() - 1 });
		return list;
	}

	void Assets::RemoveUnused()
	{
		// First what uses other assets: prefabs have materials, and materials have textures
		// Until nothing is left to do, because a prefab can use another one (Chapter 60b)
		while (std::erase_if(s_Prefabs, [](const auto& entry) { return entry.second.use_count() == 1; }) > 0) {}
		std::erase_if(s_Materials, [](const auto& entry) { return entry.second.use_count() == 1; });
		std::erase_if(s_SavedMaterials, [](const auto& entry) { return FindMaterials(entry.first).empty(); });
		std::erase_if(s_Models, [](const auto& entry) { return !entry.second || CountUsers(entry.second) == 0; });
		std::erase_if(s_Meshes, [](const auto& entry) { return entry.second.use_count() == 1; });
		std::erase_if(s_Textures, [](const auto& entry) { return entry.second.use_count() == 1; });

		std::erase_if(s_Skies, [](const auto& entry) { return !entry.second || entry.second.use_count() == 1; });
		std::erase_if(s_MissingSkies, [](const auto& id) { return !s_Skies.contains(id); });

		// Files that nothing comes from any more (Chapter 57)
		std::erase_if(s_Files, [](const auto& entry)
		{
			return !s_Materials.contains(entry.first) && !s_Prefabs.contains(entry.first)
				&& !s_Textures.contains({ entry.first, TextureUse::Color })
				&& !s_Textures.contains({ entry.first, TextureUse::Data });
		});
	}

	void Assets::Rename(const std::function<std::string(const std::string& id)>& getNewID)
	{
		// The files of these say other names now, and reading them again is fast
		s_Materials.clear();
		s_Prefabs.clear();
		s_SavedMaterials.clear();

		// Missing ones get a new chance, because their file may be there now
		std::erase_if(s_Models, [](const auto& entry) { return !entry.second; });
		std::erase_if(s_Meshes, [](const auto& entry) { return entry.second->IsMissing(); });
		std::erase_if(s_Textures, [](const auto& entry)
		{
			const auto file = s_Files.find(entry.first.first);
			return file == s_Files.end() || file->second.IsBroken;
		});
		std::erase_if(s_Skies, [](const auto& entry) { return !entry.second || s_MissingSkies.contains(entry.first); });
		s_MissingSkies.clear();

		const auto rename = [&](auto& assets)
		{
			for (auto& [id, asset] : std::exchange(assets, {}))
				if (const std::string other = getNewID(id); !other.empty()) assets[other] = asset;
		};
		rename(s_Models);
		rename(s_Skies);
		for (auto& [key, texture] : std::exchange(s_Textures, {}))
			if (const std::string other = getNewID(key.first); !other.empty()) s_Textures[{ other, key.second }] = texture;

		s_Files.clear();
		for (const auto& [key, texture] : s_Textures) Watch(key.first);
	}

	void Assets::Clear()
	{
		s_Prefabs.clear();
		s_SavedMaterials.clear();
		s_Models.clear();
		s_Meshes.clear();
		s_Materials.clear();
		s_Textures.clear();
		s_Skies.clear();
		s_MissingSkies.clear();
		s_Files.clear();
	}
}
