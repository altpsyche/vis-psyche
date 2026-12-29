// Editor/src/Panels/AssetDrag.cpp

#include "AssetDrag.h"
#include "Icons.h"

#include <imgui.h>

#include <sstream>
#include <utility>

namespace Editor
{
	const char* GetIcon(AssetKind kind)
	{
		switch (kind)
		{
			case AssetKind::Folder: return Icons::Folder;
			case AssetKind::Scene: return Icons::Film;
			case AssetKind::Prefab: return Icons::Cubes;
			case AssetKind::Model: return Icons::Cube;
			case AssetKind::Material: return Icons::Palette;
			case AssetKind::Texture: return Icons::Image;
			case AssetKind::Sky: return Icons::Sky;
			case AssetKind::Mesh: return Icons::Shape;
			case AssetKind::Other: break;
		}
		return Icons::File;
	}

	// The panel with the assets writes the text at the mouse, but the other panels know what is wrong
	static std::string s_Fault;

	void DragAssets(const std::vector<std::string>& ids)
	{
		if (ids.empty() || !ImGui::BeginDragDropSource()) return;
		std::string text;
		for (const std::string& id : ids)
			text += id + "\n";
		ImGui::SetDragDropPayload(AssetPayload, text.data(), text.size());  // ImGui makes a copy
		ImGui::Text("%s  %s", GetIcon(GetAssetKind(ids.front())), ids.front().substr(ids.front().rfind('/', ids.front().find('#')) + 1).c_str());
		if (ids.size() > 1)
			ImGui::TextDisabled("and %zu more", ids.size() - 1);
		if (const std::string fault = TakeDropFault(); !fault.empty())
		{
			ImGui::PushTextWrapPos(20.0f * ImGui::GetFontSize());
			ImGui::TextUnformatted(fault.c_str());
			ImGui::PopTextWrapPos();
		}
		ImGui::EndDragDropSource();
	}

	std::vector<std::string> GetDraggedAssets()
	{
		std::vector<std::string> ids;
		const ImGuiPayload* payload = ImGui::GetDragDropPayload();
		if (!payload || !payload->IsDataType(AssetPayload)) return ids;
		std::istringstream lines(std::string(static_cast<const char*>(payload->Data), payload->DataSize));
		for (std::string id; std::getline(lines, id);)
			ids.push_back(id);
		return ids;
	}

	std::string TakeDropFault() { return std::exchange(s_Fault, ""); }

	void ShowDropFault(const std::string& fault)
	{
		s_Fault = fault;
	}

	std::vector<std::string> TakeAssets(AssetKind kind)
	{
		std::vector<std::string> ids = GetDraggedAssets();
		std::erase_if(ids, [kind](const std::string& id) { return GetAssetKind(id) != kind; });
		if (ids.empty()) return ids;

		// So that everybody sees where it can go, before the mouse is there
		ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(ImGuiCol_DragDropTarget, 0.5f), ImGui::GetStyle().FrameRounding);
		if (!ImGui::BeginDragDropTarget()) return {};
		const bool isDropped = ImGui::AcceptDragDropPayload(AssetPayload) != nullptr;
		ImGui::EndDragDropTarget();
		return isDropped ? ids : std::vector<std::string>();
	}
}
