// VizEngine/src/VizEngine/Core/FieldFile.cpp

#include "FieldFile.h"
#include "JsonFiles.h"
#include "Paths.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <fstream>

namespace fs = std::filesystem;

namespace VizEngine
{
	// Not an object if there is no file, or if it makes no sense
	static json ReadFile(const fs::path& file)
	{
		std::ifstream stream(file);
		return json::parse(stream, nullptr, false);  // false: no exception (Chapter 55)
	}

	static std::string ToText(const FieldGroup& group, size_t field)
	{
		json object = json::object();
		WriteField(object, group.Type.Fields[field], group.Type.Fields[field].Get(group.Object));
		return object.dump();
	}

	FieldGroup& FieldFile::AddGroup(const std::string& name, void* object)
	{
		FieldGroup& group = m_Groups.emplace_back();
		group.Type.Name = name;
		group.Object = object;
		return group;
	}

	void FieldFile::Load()
	{
		for (FieldGroup& group : m_Groups)
		{
			group.Defaults.clear();
			for (size_t i = 0; i < group.Type.Fields.size(); i++)
				group.Defaults.push_back(ToText(group, i));
		}

		std::error_code error;
		if (!fs::is_regular_file(m_File, error)) return;  // The first start

		if (!Read())
		{
			// Somebody may have worked on it, so keep it. We would write over it (Chapter 55b)
			fs::path broken = m_File;
			broken.replace_extension(".broken.json");
			fs::rename(m_File, broken, error);
			VP_CORE_WARN("{} is not a valid JSON object. It is now called {}, and all values are the default ones",
				Paths::ToUtf8(m_File), Paths::ToUtf8(broken.filename()));
		}
	}

	bool FieldFile::Read()
	{
		const json root = ReadFile(m_File);
		if (!root.is_object()) return false;

		for (FieldGroup& group : m_Groups)
		{
			const auto object = root.find(group.Type.Name);
			if (!group.Type.Saved || object == root.end()) continue;
			if (!object->is_object())
			{
				VP_CORE_WARN("\"{}\" must be a group in braces, not {}", group.Type.Name, object->dump());
				continue;
			}
			for (const ComponentField& field : group.Type.Fields)
				ReadField(*object, field, field.Get(group.Object));
		}
		Clamp();
		return true;
	}

	void FieldFile::Save() const
	{
		if (m_File.empty()) return;  // No user folder (Chapter 55)

		const json old = ReadFile(m_File);
		json root = old.is_object() ? old : json::object();
		for (const FieldGroup& group : m_Groups)
		{
			if (!group.Type.Saved) continue;
			json& object = root[group.Type.Name];
			if (!object.is_object())
				object = json::object();
			for (const ComponentField& field : group.Type.Fields)
				WriteField(object, field, field.Get(group.Object));
		}
		if (root != old)
			WriteJson(m_File, root);
	}

	void FieldFile::Clamp()
	{
		for (FieldGroup& group : m_Groups)
		{
			for (const ComponentField& field : group.Type.Fields)
			{
				const FieldValue value = field.Get(group.Object);
				const bool hasLimits = field.Range.Min < field.Range.Max;
				ForEachValue<int>(value, [&](int& number, int)
				{
					if (!field.Choices.empty())
						number = std::clamp(number, 0, static_cast<int>(field.Choices.size()) - 1);
					else if (hasLimits)
						number = std::clamp(number, static_cast<int>(field.Range.Min), static_cast<int>(field.Range.Max));
				});
				ForEachValue<float>(value, [&](float& number, int)
				{
					if (hasLimits) number = std::clamp(number, field.Range.Min, field.Range.Max);
				});
			}
		}
	}

	bool FieldFile::IsDefault(const FieldGroup& group, size_t field) const
	{
		return ToText(group, field) == group.Defaults[field];
	}

	void FieldFile::Reset(FieldGroup& group, size_t field)
	{
		const ComponentField& description = group.Type.Fields[field];
		ReadField(json::parse(group.Defaults[field]), description, description.Get(group.Object));
	}
}
