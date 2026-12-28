// Editor/src/Panels/InspectorPanel.cpp

#include "InspectorPanel.h"
#include "HierarchyPanel.h"
#include "Icons.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Core/SceneFile.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/Inspector.h>
#include <VizEngine/GUI/UIManager.h>

#include <imgui.h>
#include <imgui_internal.h>  // ImGuiItemFlags_MixedValue

#include <algorithm>
#include <utility>

namespace Editor
{
	using VizEngine::ComponentField;
	using VizEngine::ComponentType;
	using VizEngine::Scene;

	static ImVec4 ToColor(const glm::vec3& color) { return ImVec4(color.x, color.y, color.z, 1.0f); }

	static std::string GetClipboard()
	{
		const char* text = ImGui::GetClipboardText();  // nullptr if it contains no text
		return text ? text : "";
	}

	// The next item is in the same line, at its right end
	static void GoRight(float width)
	{
		ImGui::SameLine();
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - width);
	}

	void InspectorPanel::Draw(bool& isOpen, Scene& scene, const Selection& selection, const Theme& theme, EditingOptions& editing)
	{
		m_Widgets.Begin(scene, Options);  // Also if nobody sees the panel, because a change can wait for its end
		if (!isOpen) return;
		if (!ImGui::Begin(Name, &isOpen))
		{
			ImGui::End();
			return;
		}

		if (m_IsLocked)
			m_Locked.Update(scene);
		m_IsLocked &= m_Locked.GetCount() > 0;  // All of them can be gone
		const Selection& shown = m_IsLocked ? m_Locked : selection;
		m_Shown = shown.GetEntities(scene);
		if (const auto main = std::find(m_Shown.begin(), m_Shown.end(), shown.GetMain()); main != m_Shown.end())
			std::rotate(m_Shown.begin(), main, main + 1);

		DrawTop(selection);
		if (m_Shown.empty())
			ImGui::TextDisabled("Nothing is selected");
		else
		{
			// Another entity has other widgets, so that no text field goes on with the text of the last one
			ImGui::PushID(static_cast<int>(entt::to_integral(m_Shown.front())));
			DrawHeader(scene, theme);
			if (ImGui::BeginChild("Components"))
				DrawComponents(scene, theme);
			ImGui::EndChild();
			DrawRemoveQuestion(scene, editing);
			ImGui::PopID();
		}
		ImGui::End();

		if (m_Next)
			std::exchange(m_Next, nullptr)();
	}

	// =========================================================================
	// Top
	// =========================================================================

	void InspectorPanel::DrawTop(const Selection& selection)
	{
		const float button = ImGui::GetFrameHeight();
		const float gap = ImGui::GetStyle().ItemSpacing.x;
		ImGui::SetNextItemWidth(-2.0f * (button + gap));
		ImGui::InputTextWithHint("##Search", "Search component or value", m_Search, sizeof(m_Search), ImGuiInputTextFlags_EscapeClearsAll);

		ImGui::SameLine();
		ImGui::BeginDisabled(!m_IsLocked && m_Shown.empty());
		ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(m_IsLocked ? ImGuiCol_Text : ImGuiCol_TextDisabled));
		if (ImGui::Button(m_IsLocked ? Icons::Lock : Icons::LockOpen, ImVec2(button, 0.0f)))
		{
			m_IsLocked = !m_IsLocked;
			m_Locked = selection;
		}
		ImGui::PopStyleColor();
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", m_IsLocked ? "Show what is selected" : "Stay with these entities, whatever is selected");

		ImGui::SameLine();
		if (ImGui::Button(Icons::Options, ImVec2(button, 0.0f)))
			ImGui::OpenPopup("Options");
		ImGui::SetItemTooltip("Options, also in the preferences");
		if (!ImGui::BeginPopup("Options")) return;
		VizEngine::FieldFile fields{ std::filesystem::path() };  // Only for the names, as in the hierarchy (Chapter 69)
		DescribeOptions(fields);
		for (const ComponentField& field : fields.GetGroups()[0].Type.Fields)
		{
			if (field.Hidden) continue;
			ImGui::SetNextItemWidth(8.0f * ImGui::GetFontSize());
			VizEngine::DrawField(VizEngine::Engine::Get().GetUIManager(), field, field.Get(&Options));
		}
		ImGui::EndPopup();
	}

	void InspectorPanel::DrawHeader(Scene& scene, const Theme& theme)
	{
		const entt::entity main = m_Shown.front();
		const auto count = std::count_if(m_Shown.begin(), m_Shown.end(), [&](entt::entity entity) { return scene.IsEnabled(entity); });
		bool isOn = count > 0;
		ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, count > 0 && count < static_cast<std::ptrdiff_t>(m_Shown.size()));
		if (ImGui::Checkbox("##On", &isOn))
		{
			for (entt::entity entity : m_Shown)
				scene.SetEnabled(entity, isOn);
		}
		ImGui::PopItemFlag();
		ImGui::SetItemTooltip("On or off, with everything below");

		ImGui::SameLine();
		ImGui::AlignTextToFramePadding();
		if (m_Shown.size() > 1)
		{
			ImGui::Text("%zu entities", m_Shown.size());
			return;
		}

		// The name counts at the end, because an entity needs one while somebody types too
		ImGui::TextUnformatted(GetIcon(GetKind(scene, main)));
		ImGui::SameLine();
		if (!m_IsNaming)
			m_NewName = GetName(scene, main);
		ImGui::SetNextItemWidth(-FLT_MIN);
		VizEngine::Engine::Get().GetUIManager().InputText("##Name", m_NewName);
		m_IsNaming = ImGui::IsItemActive();
		if (ImGui::IsItemDeactivatedAfterEdit())
			RenameEntity(scene, main, m_NewName);

		std::vector<entt::entity> copies = VizEngine::GetPrefabCopies(scene, main);
		if (copies.empty()) return;
		const bool isMissing = VizEngine::IsPrefabMissing(scene, main);
		const std::string text = (copies.front() == main ? "Copy of " : "Part of ") + VizEngine::GetPrefabPath(scene, copies.front())
			+ (isMissing ? ", which is missing" : "");
		ImGui::PushStyleColor(ImGuiCol_Text, isMissing ? ToColor(theme.Error) : ToColor(theme.DimText));
		ImGui::TextWrapped("%s", text.c_str());
		ImGui::PopStyleColor();
	}

	// =========================================================================
	// Components
	// =========================================================================

	bool InspectorPanel::PassesSearch(const ComponentType& type, const ComponentField* field) const
	{
		const ImGuiTextFilter filter(m_Search);
		std::string words = type.Name + " " + ToWords(type.Name);
		if (field)
			words += " " + field->Name + " " + ToWords(field->Name) + " " + field->Help;
		return filter.PassFilter(words.c_str());
	}

	void InspectorPanel::DrawComponents(Scene& scene, const Theme& theme)
	{
		const ComponentList components = ListComponents(scene.GetRegistry(), m_Shown);
		const bool isSearch = m_Search[0] != '\0';
		bool hasFound = false;
		for (const ComponentType* type : components.Common)
		{
			if (type->Name != "Name")  // The header has it
				hasFound |= DrawSection(scene, *type, isSearch);
		}
		if (isSearch)
		{
			if (!hasFound)
				ImGui::TextDisabled("Nothing found");
			return;
		}

		if (!components.Partly.empty())
		{
			std::string names;
			for (const ComponentType* type : components.Partly)
				names += (names.empty() ? "" : ", ") + ToWords(type->Name);
			ImGui::PushStyleColor(ImGuiCol_Text, ToColor(theme.DimText));
			ImGui::TextWrapped("Only in some: %s", names.c_str());
			ImGui::PopStyleColor();
		}
		for (const std::string& name : components.Unknown)
		{
			ImGui::TextDisabled("%s (unknown)", name.c_str());
			ImGui::SetItemTooltip("Nobody has registered this component. It is kept as it is in the file");
		}
		ImGui::Spacing();
		DrawAddList(scene, components);
	}

	bool InspectorPanel::DrawSection(Scene& scene, const ComponentType& type, bool isSearch)
	{
		std::vector<const ComponentField*> fields;
		const bool isWhole = !isSearch || PassesSearch(type, nullptr);
		for (const ComponentField& field : type.Fields)
			if (!field.Hidden && (isWhole || PassesSearch(type, &field))) fields.push_back(&field);
		if (!isWhole && fields.empty()) return false;

		// The state is the same for all entities. It is in the preferences, so it lasts
		const std::string entry = type.Name + ",";
		const size_t place = Options.Closed.find(entry);
		const bool isClosed = place != std::string::npos && (place == 0 || Options.Closed[place - 1] == ',');
		ImGui::PushID(type.Name.c_str());
		ImGui::SetNextItemOpen(isSearch || !isClosed);
		const bool isOpen = ImGui::CollapsingHeader(ToWords(type.Name).c_str(), ImGuiTreeNodeFlags_AllowOverlap);
		if (ImGui::IsItemToggledOpen() && !isSearch)
		{
			if (isClosed)
				Options.Closed.erase(place, entry.size());
			else
				Options.Closed += entry;
		}
		ImGui::OpenPopupOnItemClick("Component", ImGuiPopupFlags_MouseButtonRight);
		GoRight(ImGui::GetFrameHeight());
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
		if (ImGui::Button(Icons::Menu, ImVec2(ImGui::GetFrameHeight(), 0.0f)))
			ImGui::OpenPopup("Component");
		ImGui::PopStyleColor();
		DrawSectionMenu(scene, type);
		ImGui::PopID();

		// All sections are one table for ImGui, so that their columns have the same width
		if (isOpen && !fields.empty() && ImGui::BeginTable("Fields", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.36f);
			ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.64f);
			ImGui::PushID(type.Name.c_str());
			for (const ComponentField* field : fields)
				DrawField(scene, { &type, field });
			ImGui::PopID();
			ImGui::EndTable();
		}
		return true;
	}

	void InspectorPanel::DrawSectionMenu(Scene& scene, const ComponentType& type)
	{
		if (!ImGui::BeginPopup("Component")) return;
		const std::string words = ToWords(type.Name);
		if (ImGui::MenuItem("Copy", nullptr, false, type.Saved))
			ImGui::SetClipboardText(VizEngine::WriteComponent(scene, m_Shown.front(), type.Name).c_str());
		if (ImGui::MenuItem("Paste Values", nullptr, false, VizEngine::FindComponent(GetClipboard()) == type.Name))
			m_Next = [this, &scene] { VizEngine::ReadComponent(GetClipboard(), "The clipboard", scene, m_Shown); };
		if (ImGui::MenuItem("Reset"))
			ResetComponent(scene.GetRegistry(), m_Shown, type);
		ImGui::SetItemTooltip("All values as in a new component. Meshes, materials, skies and entities stay");
		ImGui::Separator();
		const std::string fault = CheckRemove(scene, m_Shown, type);
		if (ImGui::MenuItem(("Remove " + words).c_str(), nullptr, false, fault.empty()))
		{
			m_Removed = type.Name;
			m_IsQuestionNew = true;
		}
		if (!fault.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("%s", fault.c_str());
		ImGui::EndPopup();
	}

	void InspectorPanel::DrawField(Scene& scene, const FieldPlace& place)
	{
		entt::registry& registry = scene.GetRegistry();
		const ComponentField& field = *place.Field;
		ImGui::PushID(field.Name.c_str());
		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(ToWords(field.Name).c_str());
		if (!field.Help.empty())
			ImGui::SetItemTooltip("%s", field.Help.c_str());
		ImGui::OpenPopupOnItemClick("Field", ImGuiPopupFlags_MouseButtonRight);

		// Without a button, its place stays empty, so that nothing moves
		const float button = ImGui::GetFrameHeight();
		const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
		const std::optional<StoredValue> standard = GetDefault(place);
		const bool canReset = standard && !HasValue(registry, m_Shown, place, *standard);
		if (place.Type->Name == "Transform" && field.Name == "Scale")
		{
			GoRight(button);
			ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(Options.KeepProportions ? ImGuiCol_Text : ImGuiCol_TextDisabled));
			if (ImGui::Button(Icons::Link, ImVec2(button, 0.0f)))
				Options.KeepProportions = !Options.KeepProportions;
			ImGui::PopStyleColor();
			ImGui::SetItemTooltip("Keep the proportions");
		}

		ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(-(button + gap));
		m_Widgets.Draw(m_Shown, place);
		if (canReset)
		{
			GoRight(button);
			if (ImGui::Button(Icons::Reset, ImVec2(button, 0.0f)))
				SetValue(registry, m_Shown, place, *standard);
			ImGui::SetItemTooltip("Back to the default");
		}

		if (ImGui::BeginPopup("Field"))
		{
			if (ImGui::MenuItem("Copy Value", nullptr, false, place.Type->Saved))
				ImGui::SetClipboardText(VizEngine::WriteComponent(scene, m_Shown.front(), place.Type->Name, field.Name).c_str());
			if (ImGui::MenuItem("Paste Value", nullptr, false, VizEngine::FindComponent(GetClipboard(), field.Name) == place.Type->Name))
				m_Next = [this, &scene, name = field.Name] { VizEngine::ReadComponent(GetClipboard(), "The clipboard", scene, m_Shown, name); };
			if (ImGui::MenuItem("Reset", nullptr, false, canReset))
				SetValue(registry, m_Shown, place, *standard);
			ImGui::EndPopup();
		}
		ImGui::PopID();
	}

	// =========================================================================
	// Adding and removing
	// =========================================================================

	void InspectorPanel::DrawAddList(Scene& scene, const ComponentList& components)
	{
		ImGui::SetNextItemWidth(-FLT_MIN);
		const bool isChosen = m_AddList.Draw("##Add", "Add Component", [&components]
		{
			std::vector<PickerItem> items;
			for (const ComponentType* type : components.Missing)
				items.push_back({ ToWords(type->Name) });
			return items;
		});
		if (isChosen)
		{
			for (const ComponentType* type : components.Missing)
			{
				if (ToWords(type->Name) == m_AddList.GetChosen().Name)
					m_Next = [this, &scene, type] { AddComponent(scene.GetRegistry(), m_Shown, *type); };
			}
		}

		ImGui::SetItemTooltip("Right click: paste a copied component");

		// Also a component that is not here yet
		if (ImGui::BeginPopupContextItem("Paste"))
		{
			if (ImGui::MenuItem("Paste Component", nullptr, false, !VizEngine::FindComponent(GetClipboard()).empty()))
				m_Next = [this, &scene] { VizEngine::ReadComponent(GetClipboard(), "The clipboard", scene, m_Shown); };
			ImGui::EndPopup();
		}
	}

	void InspectorPanel::DrawRemoveQuestion(Scene& scene, EditingOptions& editing)
	{
		const ComponentType* type = VizEngine::ComponentRegistry::Find(m_Removed);
		const auto remove = [&] { m_Next = [this, &scene, type] { RemoveComponent(scene.GetRegistry(), m_Shown, *type); }; };
		if (std::exchange(m_IsQuestionNew, false))
		{
			if (editing.AskBeforeDelete)
				ImGui::OpenPopup("Remove?");
			else if (type)
				remove();
		}
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Remove?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		if (m_Shown.size() == 1)
			ImGui::Text("Remove %s from \"%s\"?", ToWords(m_Removed).c_str(), GetName(scene, m_Shown.front()).c_str());
		else
			ImGui::Text("Remove %s from %zu entities?", ToWords(m_Removed).c_str(), m_Shown.size());
		ImGui::TextDisabled("This cannot be undone.");
		ImGui::Spacing();
		bool isQuiet = !editing.AskBeforeDelete;
		if (ImGui::Checkbox("Do not ask again", &isQuiet))
			editing.AskBeforeDelete = !isQuiet;
		const bool isDone = ImGui::Button("Remove") || (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !ImGui::IsAnyItemFocused());
		ImGui::SetItemDefaultFocus();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		if (isDone && type)
			remove();
		if (isDone || isCancelled || !type)  // A new build of the game can come without it
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	void InspectorPanel::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Inspector", Options)
			.Field("Shift Together", &InspectorOptions::ShiftTogether).Help("Dragging a number changes it by the same amount for all selected entities. Otherwise, all get the same number")
			.Field("Keep Proportions", &InspectorOptions::KeepProportions).Help("One number of a scale changes the other two")
			.Field("Colored Axes", &InspectorOptions::ColorAxes)
			.Field("Digits", &InspectorOptions::Digits, { 0.0f, 6.0f }).Help("After the decimal point")
			.Hidden("Closed", &InspectorOptions::Closed);
	}
}
