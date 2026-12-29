// Editor/src/Core/ImportSources.cpp

#include "ImportSources.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>

#include <algorithm>
#include <utility>
#include <vector>

namespace Editor
{
	using VizEngine::Paths;

	struct SavedSources
	{
		std::vector<std::string> Files;
		std::vector<std::string> Sources;  // In the same order
	};

	static void Describe(VizEngine::FieldFile& file, SavedSources& saved)
	{
		file.AddGroup(Paths::ToUtf8(Paths::Resolve("assets")), saved)
			.Field("Files", &SavedSources::Files)
			.Field("Sources", &SavedSources::Sources);
	}

	void ImportSources::Load()
	{
		SavedSources saved;
		VizEngine::FieldFile file(m_File);
		Describe(file, saved);
		file.Read();
		m_Sources.clear();
		for (size_t i = 0; i < std::min(saved.Files.size(), saved.Sources.size()); i++) m_Sources[saved.Files[i]] = saved.Sources[i];
	}

	void ImportSources::Save()
	{
		// Files that somebody has deleted
		std::error_code error;
		std::erase_if(m_Sources, [&](const auto& each) { return !std::filesystem::exists(Paths::Resolve(each.first), error); });

		SavedSources saved;
		for (const auto& [path, source] : m_Sources)
		{
			saved.Files.push_back(path);
			saved.Sources.push_back(source);
		}
		VizEngine::FieldFile file(m_File);
		Describe(file, saved);
		file.Save();
	}

	void ImportSources::Add(const std::map<std::string, std::string>& sources)
	{
		for (const auto& [path, source] : sources) m_Sources[path] = source;
		Save();
	}

	std::string ImportSources::Get(const std::string& path) const
	{
		const auto found = m_Sources.find(path);
		return found != m_Sources.end() ? found->second : "";
	}

	void ImportSources::Rename(const NewNames& names)
	{
		for (const auto& [path, source] : std::exchange(m_Sources, {})) m_Sources[GetNewName(path, names)] = source;
		Save();
	}
}
