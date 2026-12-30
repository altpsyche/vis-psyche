// Editor/src/Panels/Picker.cpp

#include "Picker.h"

#include <imgui.h>

#include <algorithm>

namespace Editor
{
	bool Picker::Draw(const char* label, const std::string& preview, const std::function<std::vector<PickerItem>()>& list, bool canType)
	{
		const float width = std::max(ImGui::CalcItemWidth(), 18.0f * ImGui::GetFontSize());
		ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
		if (!ImGui::BeginCombo(label, preview.c_str(), ImGuiComboFlags_HeightLargest)) return false;
		if (ImGui::IsWindowAppearing())
		{
			m_Items = list();
			m_Search[0] = '\0';
			ImGui::SetKeyboardFocusHere();
		}

		ImGui::SetNextItemWidth(-FLT_MIN);
		const bool isEnter = ImGui::InputTextWithHint("##Search", canType ? "Search, or type an ID" : "Search", m_Search, sizeof(m_Search),
			ImGuiInputTextFlags_EnterReturnsTrue);

		ImGuiTextFilter filter(m_Search);
		std::vector<const PickerItem*> found;
		for (const PickerItem& item : m_Items)
			if (filter.PassFilter((item.Folder + item.Name).c_str())) found.push_back(&item);

		const PickerItem* chosen = isEnter && !found.empty() && (!canType || found.size() == 1) ? found.front() : nullptr;
		PickerItem typed;
		typed.Name = m_Search;
		// Chapter 72g
		const bool hasPictures = GetPicture && std::any_of(m_Items.begin(), m_Items.end(), [](const PickerItem& item) { return !item.Asset.empty(); });
		const float height = hasPictures ? 2.4f * ImGui::GetFontSize() : ImGui::GetTextLineHeight();
		// As high as the whole list, so that it does not jump during a search
		const size_t lines = std::clamp(m_Items.size() + (canType ? 1 : 0), size_t(1), size_t(hasPictures ? 9 : 14));
		if (ImGui::BeginChild("Items", ImVec2(0.0f, static_cast<float>(lines) * (height + ImGui::GetStyle().ItemSpacing.y))))
		{
			if (canType && m_Search[0] != '\0' && (ImGui::Selectable(("Use \"" + typed.Name + "\"").c_str()) || (isEnter && !chosen)))
				chosen = &typed;

			ImGuiListClipper clipper;
			clipper.Begin(static_cast<int>(found.size()), height + ImGui::GetStyle().ItemSpacing.y);
			while (clipper.Step())
			{
				for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
				{
					ImGui::PushID(i);
					if (ImGui::Selectable("##Item", false, ImGuiSelectableFlags_None, ImVec2(0.0f, height)))
						chosen = found[i];
					if (hasPictures)
						DrawTooltip(*found[i]);
					ImGui::SameLine(0.0f, 0.0f);
					if (hasPictures)
					{
						const std::string& asset = found[i]->Asset;
						if (asset.empty())  // "None", or a folder (Chapter 73c)
						{
							const ImVec2 corner = ImGui::GetCursorScreenPos();
							ImGui::Dummy(ImVec2(height, height));
							if (const char* icon = found[i]->Icon)
							{
								const ImVec2 size = ImGui::CalcTextSize(icon);
								ImGui::GetWindowDrawList()->AddText(ImVec2(corner.x + 0.5f * (height - size.x), corner.y + 0.5f * (height - size.y)),
									ImGui::GetColorU32(ImGuiCol_TextDisabled), icon);
							}
						}
						else DrawAsset(GetPicture(asset), GetAssetKind(asset), height);
						ImGui::SameLine();
						// The folder is below the name
						const float text = (found[i]->Folder.empty() ? 1.0f : 2.0f) * ImGui::GetTextLineHeight();
						ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 0.5f * (height - text));
						ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, 0.0f);
						ImGui::BeginGroup();
					}
					if (found[i]->Icon && !hasPictures)
					{
						// The icons are not equally wide, but the names begin at the same place
						const float left = ImGui::GetCursorPosX();
						ImGui::TextDisabled("%s", found[i]->Icon);
						ImGui::SameLine(left + 1.6f * ImGui::GetFontSize());
					}
					ImGui::TextUnformatted(found[i]->Name.c_str());
					if (!found[i]->Folder.empty())
					{
						if (!hasPictures)
						{
							ImGui::SetItemTooltip("%s%s", found[i]->Folder.c_str(), found[i]->Name.c_str());
							ImGui::SameLine();
						}
						ImGui::TextDisabled("%s", found[i]->Folder.c_str());
					}
					if (hasPictures)
					{
						ImGui::PopStyleVar();  // Not for the space below the line
						ImGui::EndGroup();
					}
					ImGui::PopID();
				}
			}
			if (found.empty() && !canType)
				ImGui::TextDisabled("Nothing found");
		}
		ImGui::EndChild();
		if (chosen)
		{
			m_Chosen = *chosen;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndCombo();
		return chosen != nullptr;
	}

	// Chapter 72g
	void Picker::DrawTooltip(const PickerItem& item) const
	{
		if (item.Asset.empty() || !ImGui::BeginItemTooltip()) return;
		if (const VizEngine::Texture* picture = GetPicture(item.Asset))
			DrawLargePicture(*picture, 16.0f * ImGui::GetFontSize());
		ImGui::TextUnformatted(item.Asset.c_str());
		ImGui::EndTooltip();
	}
}
