#include "Assets.h"
#include "VizEngine/Core/Paths.h"
#include "VizEngine/Log.h"

#include <charconv>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <utility>

namespace VizEngine
{
	static std::map<std::string, std::shared_ptr<Model>> s_Models;      // nullptr for a file that failed
	static std::map<std::string, std::shared_ptr<Mesh>> s_Meshes;       // Only shapes. A model owns its meshes
	static std::map<std::string, std::shared_ptr<Texture>> s_Textures;  // Files, and pink ones
	static std::set<std::string> s_MissingMeshes;                       // Already in the log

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
			(id.compare(hash, 6, "#mesh/") == 0 || id.compare(hash, 9, "#texture/") == 0))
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
		const auto known = s_Meshes.find(clean);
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

		if (s_MissingMeshes.insert(id).second)
			VP_CORE_ERROR("There is no mesh \"{}\"", id);
		return nullptr;
	}

	std::shared_ptr<Texture> Assets::GetTexture(const std::string& id)
	{
		const std::string clean = CleanID(id);
		const std::string key = clean.empty() ? id : clean;
		const auto known = s_Textures.find(key);
		if (known != s_Textures.end())
			return known->second;

		std::shared_ptr<Texture> texture;
		const auto [file, part] = Split(key);
		if (part.empty())
		{
			texture = std::make_shared<Texture>(file);
		}
		else if (const auto model = GetModel(file))
		{
			const auto& textures = model->GetTextures();
			for (size_t i = 0; i < textures.size(); i++)
			{
				if (textures[i] && part == "texture/" + std::to_string(i))
					return textures[i];
			}
		}

		// One pink texture per ID, not one for all: FindID() must still know what is missing
		if (!texture || texture->GetID() == 0)
		{
			VP_CORE_ERROR("There is no texture \"{}\", it will be pink", id);
			const unsigned char pink[] = { 255, 0, 255 };
			texture = std::make_shared<Texture>(pink, 1, 1, 3);
			texture->SetName(key);
		}
		return s_Textures[key] = texture;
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

	std::string Assets::FindID(const std::shared_ptr<Texture>& texture)
	{
		if (!texture) return "";
		for (const auto& [id, loaded] : s_Textures)
		{
			if (loaded == texture) return id;
		}
		for (const auto& [path, model] : s_Models)
		{
			for (size_t i = 0; model && i < model->GetTextures().size(); i++)
			{
				if (model->GetTextures()[i] == texture) return path + "#texture/" + std::to_string(i);
			}
		}
		return "";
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
		for (const auto& [id, texture] : s_Textures)
			list.push_back({ id, texture.use_count() - 1 });
		return list;
	}

	void Assets::RemoveUnused()
	{
		// Forget failures too, so a repaired file gets a second chance
		s_MissingMeshes.clear();
		std::erase_if(s_Models, [](const auto& entry) { return !entry.second || CountUsers(entry.second) == 0; });
		std::erase_if(s_Meshes, [](const auto& entry) { return entry.second.use_count() == 1; });
		std::erase_if(s_Textures, [](const auto& entry) { return entry.second.use_count() == 1; });
	}

	void Assets::Clear()
	{
		s_MissingMeshes.clear();
		s_Models.clear();
		s_Meshes.clear();
		s_Textures.clear();
	}
}
