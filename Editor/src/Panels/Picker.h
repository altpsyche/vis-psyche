// Editor/src/Panels/Picker.h
// Chapter 70: Inspector — a list with a search, for long lists.
// Chapter 72g: Materials — pictures of assets in the list.
// Chapter 73c: Export — folders in a list with pictures.

#pragma once

#include "AssetPicture.h"

#include <entt/entity/entity.hpp>

#include <functional>
#include <string>
#include <vector>

namespace Editor
{
	struct PickerItem
	{
		std::string Name;
		std::string Folder = {};  // Dim, after the name
		const char* Icon = nullptr;
		entt::entity Entity = entt::null;  // If it stands for one
		std::string Asset = {};            // Or its ID, for a picture (Chapter 72g)
	};

	/** Only one can be open at a time, so one object serves all fields of a panel. */
	class Picker
	{
	public:
		PictureSource GetPicture;  // Without it, there are only names (Chapter 72g)

		/**
		 * Looks like a field with an arrow, and opens the list.
		 * @param list Runs only when the list opens, because it can look at all entities or files
		 * @param canType What somebody has typed is an item too
		 * @return True if something was chosen. See GetChosen()
		 */
		bool Draw(const char* label, const std::string& preview, const std::function<std::vector<PickerItem>()>& list, bool canType = false);

		const PickerItem& GetChosen() const { return m_Chosen; }

	private:
		void DrawTooltip(const PickerItem& item) const;

		std::vector<PickerItem> m_Items;
		PickerItem m_Chosen;
		char m_Search[256] = "";
	};
}
