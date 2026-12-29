// Editor/src/Core/BrowserPlaces.h
// Chapter 72: Asset Browser — the open folder, the way there, and the favorites.
// Chapter 72d: Changing Files — Rename.

#pragma once

#include "AssetFiles.h"
#include "AssetList.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Editor
{
	class BrowserPlaces
	{
	public:
		/** @param file Has the places of all projects */
		explicit BrowserPlaces(std::filesystem::path file) : m_File(std::move(file)) {}

		void Load();

		const std::string& GetFolder() const { return m_Way[m_Place]; }
		void Go(const std::string& folder);  // Forgets where Forward() would lead to

		bool CanGo(int steps) const;         // -1: back, 1: forward
		void GoStep(int steps);

		const std::vector<std::string>& GetFavorites() const { return m_Favorites; }
		bool IsFavorite(const std::string& folder) const;
		void SwitchFavorite(const std::string& folder);

		/** Another program can delete the open folder. Then the next one above it opens. */
		void Check(const ProjectFiles& files);

		void Rename(const NewNames& names);  // Chapter 72d

	private:
		void Save() const;

		std::filesystem::path m_File;
		std::vector<std::string> m_Way = { "assets" };
		size_t m_Place = 0;
		std::vector<std::string> m_Favorites;
	};
}
