// Editor/src/Core/TextureSets.cpp

#include "TextureSets.h"
#include "AssetList.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Material.h>

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <map>
#include <set>

namespace Editor
{
	using VizEngine::Assets;
	using VizEngine::TextureUse;

	enum class Map { Color, Normal, Roughness, RoughnessMetallic, Packed, Occlusion, Emissive, NoPlace, Unknown };

	// The words of Poly Haven, ambientCG, the glTF samples and the usual programs
	static const std::map<std::string, Map> s_Words =
	{
		{ "diff", Map::Color }, { "diffuse", Map::Color }, { "albedo", Map::Color }, { "basecolor", Map::Color }, { "color", Map::Color }, { "colour", Map::Color }, { "col", Map::Color },
		{ "nor", Map::Normal }, { "norgl", Map::Normal }, { "normal", Map::Normal }, { "normalgl", Map::Normal }, { "normalopengl", Map::Normal }, { "nrm", Map::Normal },
		{ "rough", Map::Roughness }, { "roughness", Map::Roughness }, { "rgh", Map::Roughness },
		{ "roughmetal", Map::RoughnessMetallic }, { "metallicroughness", Map::RoughnessMetallic }, { "roughnessmetallic", Map::RoughnessMetallic },
		// Occlusion in red, roughness in green, metallic in blue
		{ "arm", Map::Packed }, { "orm", Map::Packed }, { "occlusionroughmetal", Map::Packed }, { "occlusionroughnessmetallic", Map::Packed },
		{ "ao", Map::Occlusion }, { "occlusion", Map::Occlusion }, { "ambientocclusion", Map::Occlusion },
		{ "emissive", Map::Emissive }, { "emission", Map::Emissive }, { "emit", Map::Emissive },
		// In a normal map for DirectX, green points down: every dent would become a bump
		{ "nordx", Map::NoPlace }, { "normaldx", Map::NoPlace }, { "normaldirectx", Map::NoPlace },
		{ "metal", Map::NoPlace }, { "metallic", Map::NoPlace }, { "metalness", Map::NoPlace },
		{ "disp", Map::NoPlace }, { "displacement", Map::NoPlace }, { "height", Map::NoPlace }, { "bump", Map::NoPlace }, { "spec", Map::NoPlace }, { "specular", Map::NoPlace },
		{ "opacity", Map::NoPlace }, { "mask", Map::NoPlace }, { "thickness", Map::NoPlace },
	};

	static bool IsLetter(char c) { return std::isalnum(static_cast<unsigned char>(c)) || (c & 0x80); }
	static bool IsUpper(char c) { return c >= 'A' && c <= 'Z'; }
	static bool IsLower(char c) { return c >= 'a' && c <= 'z'; }

	// Where the words begin: brick|Base|Color, brick_|nor_|gl
	static std::vector<size_t> FindWords(const std::string& name)
	{
		std::vector<size_t> starts;
		for (size_t i = 0; i < name.size(); i++)
		{
			if (!IsLetter(name[i])) continue;
			if (i == 0 || !IsLetter(name[i - 1]) || (IsUpper(name[i]) && IsLower(name[i - 1]))) starts.push_back(i);
		}
		return starts;
	}

	// Lowercase, without what is between the words
	static std::string Join(const std::string& name)
	{
		std::string result;
		for (const char c : name)
			if (IsLetter(c)) result += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return result;
	}

	// 1k, 2048 or JPG say nothing about the kind of map
	static bool IsSize(const std::string& word)
	{
		static const std::set<std::string> others = { "512", "1024", "2048", "4096", "8192", "jpg", "png" };
		return others.contains(word) || (word.size() > 1 && word.back() == 'k' && std::all_of(word.begin(), word.end() - 1, [](char c) { return c >= '0' && c <= '9'; }));
	}

	static void RemoveSizes(std::string& name)
	{
		while (true)
		{
			while (!name.empty() && !IsLetter(name.back())) name.pop_back();
			const std::vector<size_t> words = FindWords(name);
			if (words.size() < 2 || !IsSize(Join(name.substr(words.back())))) return;
			name.resize(words.back());
		}
	}

	// Takes the words away that say what is on the picture
	static Map TakeMap(std::string& name)
	{
		RemoveSizes(name);
		const std::vector<size_t> words = FindWords(name);
		for (size_t count = std::min<size_t>(words.size(), 3); count > 0; count--)  // "normal gl" before "gl"
		{
			const size_t start = words[words.size() - count];
			std::string ending = Join(name.substr(start));
			while (!ending.empty() && std::isdigit(static_cast<unsigned char>(ending.back()))) ending.pop_back();  // roughness255
			const auto found = s_Words.find(ending);
			if (found == s_Words.end()) continue;
			name.resize(start);
			RemoveSizes(name);  // ambientCG has the size in the middle: Bricks001_1K-JPG_Color
			return found->second;
		}
		return Map::Unknown;
	}

	std::vector<TextureSet> FindTextureSets(const std::vector<std::string>& ids, std::vector<std::string>& leftOut)
	{
		struct Group
		{
			std::string Name;
			std::map<Map, std::string> Files;
		};
		std::map<std::string, Group> groups;  // In a folder, upper and lower case do not make a difference
		for (const std::string& id : ids)
		{
			const std::string folder = GetFolder(id);
			std::string name = id.substr(folder.size() + 1);
			name.resize(name.rfind('.'));
			const Map map = TakeMap(name);
			if (name.empty()) name = folder.substr(folder.rfind('/') + 1);  // bricks/color.jpg
			Group& group = groups[folder + "/" + Join(name)];
			if (group.Name.empty()) group.Name = name;
			if (!group.Files.try_emplace(map, id).second) leftOut.push_back(id);
		}

		std::vector<TextureSet> sets;
		for (auto& [key, group] : groups)
		{
			std::set<std::string> used;
			const auto take = [&](std::initializer_list<Map> maps)  // The first one is the best one
			{
				for (const Map map : maps)
				{
					const auto found = group.Files.find(map);
					if (found == group.Files.end()) continue;
					used.insert(found->second);
					return found->second;
				}
				return std::string();
			};
			TextureSet set;
			set.Name = group.Name;
			set.Color = take({ Map::Color, Map::Unknown });
			set.MetallicRoughness = take({ Map::Packed, Map::RoughnessMetallic, Map::Roughness });
			set.HasMetallic = group.Files.contains(Map::Packed) || group.Files.contains(Map::RoughnessMetallic);
			set.Normal = take({ Map::Normal });
			set.Occlusion = take({ Map::Occlusion, Map::Packed });
			set.Emissive = take({ Map::Emissive });
			for (const auto& [map, id] : group.Files)
				if (!used.contains(id)) leftOut.push_back(id);
			if (!used.empty()) sets.push_back(set);
		}
		return sets;
	}

	std::shared_ptr<VizEngine::Material> MakeMaterial(const TextureSet& set)
	{
		auto material = std::make_shared<VizEngine::Material>();
		const auto load = [](const std::string& id, TextureUse use) { return id.empty() ? nullptr : Assets::GetTexture(id, use); };
		material->BaseColorTexture = load(set.Color, TextureUse::Color);
		material->MetallicRoughnessTexture = load(set.MetallicRoughness, TextureUse::Data);
		material->NormalTexture = load(set.Normal, TextureUse::Data);
		material->OcclusionTexture = load(set.Occlusion, TextureUse::Data);
		material->EmissiveTexture = load(set.Emissive, TextureUse::Color);

		// The shader multiplies them with the textures
		if (!set.MetallicRoughness.empty()) material->Roughness = 1.0f;
		if (set.HasMetallic) material->Metallic = 1.0f;
		if (!set.Emissive.empty()) material->EmissiveFactor = glm::vec3(1.0f);
		return material;
	}
}
