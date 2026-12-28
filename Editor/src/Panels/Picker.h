// Editor/src/Panels/Picker.h
// Chapter 70: Inspector — a list with a search, for long lists.

#pragma once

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
	};

	/** Only one can be open at a time, so one object serves all fields of a panel. */
	class Picker
	{
	public:
		/**
		 * Looks like a field with an arrow, and opens the list.
		 * @param list Runs only when the list opens, because it can look at all entities or files
		 * @param canType What somebody has typed is an item too
		 * @return True if something was chosen. See GetChosen()
		 */
		bool Draw(const char* label, const std::string& preview, const std::function<std::vector<PickerItem>()>& list, bool canType = false);

		const PickerItem& GetChosen() const { return m_Chosen; }

	private:
		std::vector<PickerItem> m_Items;
		PickerItem m_Chosen;
		char m_Search[256] = "";
	};
}
