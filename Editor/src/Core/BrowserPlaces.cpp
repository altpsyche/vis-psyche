// Editor/src/Core/BrowserPlaces.cpp

#include "BrowserPlaces.h"

#include <VizEngine/Core/FieldFile.h>
#include <VizEngine/Core/Paths.h>

#include <algorithm>

namespace Editor
{
	struct SavedPlaces
	{
		std::string Folder;
		std::vector<std::string> Favorites;
	};

	static void Describe(VizEngine::FieldFile& file, SavedPlaces& places)
	{
		// Each project has a group of its own, as each scene has in Visibility.cpp
		file.AddGroup(VizEngine::Paths::ToUtf8(VizEngine::Paths::Resolve("assets")), places)
			.Field("Folder", &SavedPlaces::Folder)
			.Field("Favorites", &SavedPlaces::Favorites);
	}

	void BrowserPlaces::Load()
	{
		SavedPlaces places;
		VizEngine::FieldFile file(m_File);
		Describe(file, places);
		file.Read();
		m_Way = { places.Folder.empty() ? "assets" : places.Folder };
		m_Place = 0;
		m_Favorites = places.Favorites;
	}

	void BrowserPlaces::Save() const
	{
		SavedPlaces places{ GetFolder(), m_Favorites };
		VizEngine::FieldFile file(m_File);
		Describe(file, places);
		file.Save();
	}

	void BrowserPlaces::Go(const std::string& folder)
	{
		if (folder == GetFolder()) return;
		m_Way.resize(++m_Place);
		m_Way.push_back(folder);
		Save();
	}

	bool BrowserPlaces::CanGo(int steps) const
	{
		const int place = static_cast<int>(m_Place) + steps;
		return place >= 0 && place < static_cast<int>(m_Way.size());
	}

	void BrowserPlaces::GoStep(int steps)
	{
		if (!CanGo(steps)) return;
		m_Place += steps;
		Save();
	}

	bool BrowserPlaces::IsFavorite(const std::string& folder) const
	{
		return std::find(m_Favorites.begin(), m_Favorites.end(), folder) != m_Favorites.end();
	}

	void BrowserPlaces::SwitchFavorite(const std::string& folder)
	{
		if (std::erase(m_Favorites, folder) == 0)
			m_Favorites.push_back(folder);
		Save();
	}

	void BrowserPlaces::Check(const ProjectFiles& files)
	{
		std::string& folder = m_Way[m_Place];
		while (folder != "assets" && !std::binary_search(files.Folders.begin(), files.Folders.end(), folder))
			folder = folder.starts_with("assets/") ? Editor::GetFolder(folder) : "assets";
	}

	// Chapter 72d
	void BrowserPlaces::Rename(const NewNames& names)
	{
		for (auto* folders : { &m_Way, &m_Favorites })
			for (std::string& folder : *folders) folder = GetNewName(folder, names);
		Save();
	}
}
