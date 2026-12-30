#include "MaterialFile.h"
#include "Assets.h"
#include "ComponentRegistry.h"
#include "Files.h"
#include "JsonFiles.h"
#include "Material.h"
#include "Paths.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <limits>

namespace fs = std::filesystem;

namespace VizEngine
{
	// The words in the file, in the order of the enum
	static const char* const s_AlphaNames[] = { "Opaque", "Mask", "Blend" };

	const ComponentType& GetMaterialType()
	{
		static const ComponentType s_Type = []
		{
			ComponentType type;
			type.Name = "Material";
			ComponentBuilder<Material>(type)
				.Field("BaseColor", &Material::BaseColor).Help("Multiplied with the texture. An alpha below 1 makes the surface transparent, except for Mask")
				.Field("Metallic", &Material::Metallic, { 0.0f, 1.0f })
				.Field("Roughness", &Material::Roughness, { 0.0f, 1.0f })
				.Field("AO", &Material::AO, { 0.0f, 1.0f }).Help("How much ambient light arrives")
				.Field("Emissive", &Material::EmissiveFactor, { 0.0f, 100.0f, 0.05f }).Help("Light that the surface sends out. It does not light other objects")
				.Choice("AlphaMode", &Material::Alpha, { std::begin(s_AlphaNames), std::end(s_AlphaNames) }).Help("Mask cuts holes, Blend lets the background through")
				.Field("AlphaCutoff", &Material::AlphaCutoff, { 0.0f, 1.0f }).Help("Only for Mask: below this alpha, there is a hole")
				.Field("DoubleSided", &Material::DoubleSided)
				.Texture("BaseColorTexture", &Material::BaseColorTexture, TextureUse::Color)
				.Texture("MetallicRoughnessTexture", &Material::MetallicRoughnessTexture, TextureUse::Data).Help("Green: roughness. Blue: metallic. Multiplied with the two values")
				.Texture("NormalTexture", &Material::NormalTexture, TextureUse::Data)
				.Texture("OcclusionTexture", &Material::OcclusionTexture, TextureUse::Data).Help("Red: how much ambient light arrives")
				.Texture("EmissiveTexture", &Material::EmissiveTexture, TextureUse::Color).Help("Multiplied with Emissive, so it needs a value above 0");
			return type;
		}();
		return s_Type;
	}

	// Reads the entries of one file. As in Settings.cpp, each function changes the value only if the entry makes sense
	struct MaterialReader
	{
		const json& Root;
		const std::string& File;

		void Warn(const char* key, const json& entry, const std::string& expected) const
		{
			VP_CORE_WARN("{}: \"{}\" must be {}, not {}", File, key, expected, entry.dump());
		}

		// One number, or a list of `count` numbers
		void Read(const char* key, float* values, size_t count, float max = 1.0f) const
		{
			const auto entry = Root.find(key);
			if (entry == Root.end()) return;

			const json list = count == 1 ? json::array({ *entry }) : *entry;
			if (!list.is_array() || list.size() != count ||
				!std::all_of(list.begin(), list.end(), [](const json& number) { return number.is_number(); }))
			{
				Warn(key, *entry, count == 1 ? "a number" : "a list of " + std::to_string(count) + " numbers");
				return;
			}

			for (size_t i = 0; i < count; i++)
			{
				const float number = list[i].get<float>();
				values[i] = std::clamp(number, 0.0f, max);
				if (values[i] != number)
					VP_CORE_WARN("{}: \"{}\" has the value {}, the nearest possible one is {}", File, key, number, values[i]);
			}
		}

		void Read(const char* key, bool& value) const
		{
			const auto entry = Root.find(key);
			if (entry == Root.end()) return;

			if (entry->is_boolean())
				value = entry->get<bool>();
			else
				Warn(key, *entry, "true or false");
		}

		void Read(const char* key, Material::AlphaMode& value) const
		{
			const auto entry = Root.find(key);
			if (entry == Root.end()) return;

			const auto name = std::find(std::begin(s_AlphaNames), std::end(s_AlphaNames), *entry);
			if (name != std::end(s_AlphaNames))
				value = static_cast<Material::AlphaMode>(name - std::begin(s_AlphaNames));
			else
				Warn(key, *entry, "\"Opaque\", \"Mask\" or \"Blend\"");
		}

		void Read(const char* key, std::shared_ptr<Texture>& texture, TextureUse use) const
		{
			const auto entry = Root.find(key);
			if (entry == Root.end()) return;

			if (entry->is_string())
				texture = Assets::GetTexture(entry->get<std::string>(), use);
			else
				Warn(key, *entry, "the ID of a texture");
		}
	};

	bool LoadMaterial(const fs::path& file, Material& material)
	{
		const json root = json::parse(Files::Read(file).value_or(""), nullptr, false);  // false: no exception (Chapter 55)
		if (!root.is_object())
		{
			VP_CORE_ERROR("{} is missing or not a valid JSON object", Paths::ToUtf8(file));
			return false;
		}

		material.Name = Paths::ToUtf8(file.stem());
		ReadMaterial(root, Paths::ToUtf8(file.filename()), material);
		return true;
	}

	void ReadMaterial(const json& root, const std::string& file, Material& material)
	{
		const MaterialReader reader{ root, file };
		reader.Read("baseColor", &material.BaseColor.x, 4);
		reader.Read("metallic", &material.Metallic, 1);
		reader.Read("roughness", &material.Roughness, 1);
		reader.Read("ao", &material.AO, 1);
		reader.Read("emissive", &material.EmissiveFactor.x, 3, std::numeric_limits<float>::max());
		reader.Read("alphaMode", material.Alpha);
		reader.Read("alphaCutoff", &material.AlphaCutoff, 1);
		reader.Read("doubleSided", material.DoubleSided);

		reader.Read("baseColorTexture", material.BaseColorTexture, TextureUse::Color);
		reader.Read("metallicRoughnessTexture", material.MetallicRoughnessTexture, TextureUse::Data);
		reader.Read("normalTexture", material.NormalTexture, TextureUse::Data);
		reader.Read("occlusionTexture", material.OcclusionTexture, TextureUse::Data);
		reader.Read("emissiveTexture", material.EmissiveTexture, TextureUse::Color);
	}

	static void WriteTexture(json& root, const char* key, const std::shared_ptr<Texture>& texture)
	{
		if (!texture) return;

		const std::string id = Assets::FindID(texture);
		if (!id.empty())
			root[key] = id;
		else
			VP_CORE_WARN("The texture for \"{}\" does not come from Assets, so it cannot be saved", key);
	}

	json WriteMaterial(const Material& material)
	{
		const glm::vec4& color = material.BaseColor;
		const glm::vec3& emissive = material.EmissiveFactor;

		json root;
		root["baseColor"] = { color.r, color.g, color.b, color.a };
		root["metallic"] = material.Metallic;
		root["roughness"] = material.Roughness;
		root["ao"] = material.AO;
		root["emissive"] = { emissive.r, emissive.g, emissive.b };
		root["alphaMode"] = s_AlphaNames[static_cast<int>(material.Alpha)];
		root["alphaCutoff"] = material.AlphaCutoff;
		root["doubleSided"] = material.DoubleSided;

		WriteTexture(root, "baseColorTexture", material.BaseColorTexture);
		WriteTexture(root, "metallicRoughnessTexture", material.MetallicRoughnessTexture);
		WriteTexture(root, "normalTexture", material.NormalTexture);
		WriteTexture(root, "occlusionTexture", material.OcclusionTexture);
		WriteTexture(root, "emissiveTexture", material.EmissiveTexture);
		return root;
	}

	bool SaveMaterial(const fs::path& file, const Material& material)
	{
		return WriteJson(file, WriteMaterial(material));
	}

	bool WriteJson(const fs::path& file, const json& root)
	{
		std::error_code error;
		fs::create_directories(file.parent_path(), error);
		fs::path temporary = file;
		temporary += ".tmp";
		std::ofstream stream(temporary);
		stream << root.dump(2) << '\n';
		stream.close();

		if (stream)
			fs::rename(temporary, file, error);
		if (!stream || error)
		{
			VP_CORE_ERROR("Cannot write {}", Paths::ToUtf8(file));
			return false;
		}
		return true;
	}
}
