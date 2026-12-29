// Editor/src/Panels/InspectorPanel.cpp

#include "InspectorPanel.h"
#include "HierarchyPanel.h"
#include "Icons.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/MaterialFile.h>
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

	// Something here is different from the prefab (Chapter 70b)
	static void DrawMark(const Theme& theme)
	{
		const ImVec2 place = ImGui::GetCursorScreenPos();
		const float width = std::max(2.0f, 0.15f * ImGui::GetFontSize());
		const ImRect clip = ImGui::GetCurrentWindow()->InnerClipRect;
		ImDrawList* list = ImGui::GetWindowDrawList();
		list->PushClipRect(ImVec2(clip.Min.x - 3.0f * width, clip.Min.y), clip.Max);  // It is in the padding, where a table draws nothing
		list->AddRectFilled(ImVec2(place.x - 2.5f * width, place.y), ImVec2(place.x - 1.5f * width, place.y + ImGui::GetFrameHeight()), ImGui::GetColorU32(ToColor(theme.Accent)));
		list->PopClipRect();
	}

	void InspectorPanel::Draw(bool& isOpen, Scene& scene, const Selection& selection, const Theme& theme, const PartChangeMap& changes, const std::vector<std::string>& changedMaterials, EditingOptions& editing)
	{
		// Also if nobody sees the panel, because a change can wait for its end. It ends in the scene where it has begun (Chapter 72g)
		m_Widgets.Begin(m_Materials.IsEmpty() ? scene : m_Materials.GetScene(), Options);
		ChooseTarget(selection);
		if (!m_Materials.IsEmpty())
			m_Widgets.Begin(m_Materials.GetScene(), Options);
		else
			m_Widgets.Begin(scene, Options);
		if (!isOpen) return;
		if (!ImGui::Begin(Name, &isOpen))
		{
			ImGui::End();
			return;
		}

		if (m_IsLocked)
			m_Locked.Update(scene);
		m_IsLocked &= m_Locked.GetCount() > 0 || !m_LockedMaterials.empty();  // All of them can be gone
		const Selection& shown = m_IsLocked ? m_Locked : selection;
		m_Shown = shown.GetEntities(scene);
		if (const auto main = std::find(m_Shown.begin(), m_Shown.end(), shown.GetMain()); main != m_Shown.end())
			std::rotate(m_Shown.begin(), main, main + 1);
		if (!m_Materials.IsEmpty()) m_Shown = m_Materials.GetEntities();  // Chapter 72g
		m_Changed = CollectChanges(scene, m_Shown, changes);  // Chapter 70b
		m_ChangedMaterials = changedMaterials;

		DrawTop(selection);
		if (!m_Materials.IsEmpty())
			DrawMaterialFiles(scene, theme);  // Chapter 72g
		else if (m_Shown.empty())
			ImGui::TextDisabled("Nothing is selected");
		else
			DrawEntities(scene, theme, changes, editing);
		DrawSaveAs(m_Materials.IsEmpty() ? scene : m_Materials.GetScene());
		ImGui::End();

		if (m_Next)
			VizEngine::Engine::Get().RunGame(std::exchange(m_Next, nullptr));  // It can end behaviours (Chapter 71f)
	}

	void InspectorPanel::DrawEntities(Scene& scene, const Theme& theme, const PartChangeMap& changes, EditingOptions& editing)
	{
		// Another entity has other widgets, so that no text field goes on with the text of the last one
		ImGui::PushID(static_cast<int>(entt::to_integral(m_Shown.front())));
		DrawHeader(scene, theme);
		DrawChangeList(scene, changes);
		if (ImGui::BeginChild("Components"))
			DrawComponents(scene, theme);
		ImGui::EndChild();
		DrawRemoveQuestion(scene, editing);
		ImGui::PopID();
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
			m_LockedMaterials = m_Clicked;  // Chapter 72g
		}
		ImGui::PopStyleColor();
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("%s", m_IsLocked ? "Show what is selected" : m_Materials.IsEmpty() ? "Stay with these entities, whatever is selected" : "Stay with this material, whatever is selected");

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
		if (IsChanged("Disabled"))
			DrawMark(theme);
		ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, count > 0 && count < static_cast<std::ptrdiff_t>(m_Shown.size()));
		if (ImGui::Checkbox("##On", &isOn))
		{
			for (entt::entity entity : m_Shown)
				scene.SetEnabled(entity, isOn);
		}
		ImGui::PopItemFlag();
		ImGui::SetItemTooltip("On or off, with everything below");
		if (IsChanged("Disabled"))
			ImGui::OpenPopupOnItemClick("Switch", ImGuiPopupFlags_MouseButtonRight);
		if (ImGui::BeginPopup("Switch"))
		{
			DrawChangeMenu(scene, "Disabled");
			ImGui::EndPopup();
		}

		ImGui::SameLine();
		ImGui::AlignTextToFramePadding();
		if (m_Shown.size() > 1)
		{
			ImGui::Text("%zu entities", m_Shown.size());
			return;
		}

		// The name counts at the end, because an entity needs one while somebody types too
		ImGui::TextUnformatted(GetIcon(scene, main));
		ImGui::SameLine();
		if (!m_IsNaming)
			m_NewName = GetName(scene, main);
		const bool isRenamed = IsChanged("Name.Value");  // Only the name of a part (Chapter 70b)
		ImGui::SetNextItemWidth(isRenamed ? -(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x) : -FLT_MIN);
		VizEngine::Engine::Get().GetUIManager().InputText("##Name", m_NewName);
		m_IsNaming = ImGui::IsItemActive();
		if (ImGui::IsItemDeactivatedAfterEdit())
			RenameEntity(scene, main, m_NewName);
		if (isRenamed)
		{
			GoRight(ImGui::GetFrameHeight());
			if (ImGui::Button(Icons::Reset, ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				Revert(scene, "Name.Value");
			ImGui::SetItemTooltip("Back to the name in the prefab. Right click: more");
			ImGui::OpenPopupOnItemClick("Rename", ImGuiPopupFlags_MouseButtonRight);
			if (ImGui::BeginPopup("Rename"))
			{
				DrawChangeMenu(scene, "Name.Value");
				ImGui::EndPopup();
			}
		}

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
				hasFound |= DrawSection(scene, *type, theme, isSearch);
			for (const ComponentField& field : type->Fields)
				if (field.IsMaterial && !field.IsList && !field.Hidden) hasFound |= DrawMaterial(scene, *type, field, theme, isSearch);  // Chapter 70c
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
		DrawRemoved(scene, theme);
		for (const std::string& name : components.Unknown)
		{
			ImGui::TextDisabled("%s (unknown)", name.c_str());
			ImGui::SetItemTooltip("Nobody has registered this component. It is kept as it is in the file");
		}
		ImGui::Spacing();
		DrawAddList(scene, components);
	}

	// The state is the same for all entities. It is in the preferences, so it lasts
	void InspectorPanel::Toggle(const std::string& name)
	{
		if (IsClosed(name))
			Options.Closed.erase(("," + Options.Closed).find("," + name + ","), name.size() + 1);
		else
			Options.Closed += name + ",";
	}

	// The line with the title and the button for the menu "Component"
	bool InspectorPanel::DrawSectionHeader(const std::string& name, const std::string& title, bool isSearch)
	{
		ImGui::SetNextItemOpen(isSearch || !IsClosed(name));
		const bool isOpen = ImGui::CollapsingHeader((title + "###Header").c_str(), ImGuiTreeNodeFlags_AllowOverlap);
		if (IsChanged(name))
			ImGui::SetItemTooltip("The prefab does not have this component");
		if (ImGui::IsItemToggledOpen() && !isSearch)
			Toggle(name);
		ImGui::OpenPopupOnItemClick("Component", ImGuiPopupFlags_MouseButtonRight);
		GoRight(ImGui::GetFrameHeight());
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
		if (ImGui::Button(Icons::Menu, ImVec2(ImGui::GetFrameHeight(), 0.0f)))
			ImGui::OpenPopup("Component");
		ImGui::PopStyleColor();
		return isOpen;
	}

	bool InspectorPanel::DrawSection(Scene& scene, const ComponentType& type, const Theme& theme, bool isSearch)
	{
		std::vector<const ComponentField*> fields;
		const bool isWhole = !isSearch || PassesSearch(type, nullptr);
		for (const ComponentField& field : type.Fields)
			if (!field.Hidden && (isWhole || PassesSearch(type, &field))) fields.push_back(&field);
		if (!isWhole && fields.empty()) return false;

		ImGui::PushID(type.Name.c_str());
		if (HasChange(type.Name))
			DrawMark(theme);
		const bool isOpen = DrawSectionHeader(type.Name, ToWords(type.Name), isSearch);
		DrawSectionMenu(scene, type);
		ImGui::PopID();

		// All sections are one table for ImGui, so that their columns have the same width
		if (isOpen && !fields.empty() && ImGui::BeginTable("Fields", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.36f);
			ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.64f);
			ImGui::PushID(type.Name.c_str());
			for (const ComponentField* field : fields)
				DrawField(scene, { &type, field }, theme);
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
		if (ImGui::MenuItem("Reset to Defaults"))
			ResetComponent(scene.GetRegistry(), m_Shown, type);
		ImGui::SetItemTooltip("All values as in a new component. Meshes, materials, skies and entities stay");
		DrawChangeMenu(scene, type.Name);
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

	void InspectorPanel::DrawField(Scene& scene, const FieldPlace& place, const Theme& theme)
	{
		entt::registry& registry = scene.GetRegistry();
		const ComponentField& field = *place.Field;
		ImGui::PushID(field.Name.c_str());
		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		const std::string name = place.Type->Name + "." + field.Name;
		const bool isChanged = !place.Link && IsChanged(name);  // Chapter 70b
		if (isChanged)
			DrawMark(theme);
		ImGui::AlignTextToFramePadding();
		ImGui::PushStyleColor(ImGuiCol_Text, isChanged ? ToColor(theme.Accent) : ImGui::GetStyleColorVec4(ImGuiCol_Text));
		bool isOpen = false;
		if (field.IsList && CountElements(registry, m_Shown.front(), place) > 0 && HasSameCount(registry, m_Shown, place))  // Chapter 70d
		{
			ImGui::SetNextItemOpen(!IsClosed(name));
			isOpen = ImGui::TreeNodeEx("##List", ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_FramePadding | ImGuiTreeNodeFlags_SpanAvailWidth,
				"%s", ToWords(field.Name).c_str());
			if (ImGui::IsItemToggledOpen())
				Toggle(name);
		}
		else
			ImGui::TextUnformatted(ToWords(field.Name).c_str());
		ImGui::PopStyleColor();
		if ((isChanged || !field.Help.empty()) && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip) && ImGui::BeginTooltip())
		{
			if (!field.Help.empty())
				ImGui::TextUnformatted(field.Help.c_str());
			if (isChanged)
			{
				const entt::entity entity = m_Changed[name].front();
				ImGui::Text("In the prefab: %s", VizEngine::GetValueTexts(scene, entity, VizEngine::GetPrefabCopies(scene, entity).back(), name).InFile.c_str());
			}
			ImGui::EndTooltip();
		}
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
		const bool isFromFile = !place.Link && IsFromFile(scene, m_Shown.front(), place.Type->Name) && !IsChanged(place.Type->Name);
		if (isChanged)
		{
			GoRight(button);
			if (ImGui::Button(Icons::Reset, ImVec2(button, 0.0f)))
				Revert(scene, name);
			ImGui::SetItemTooltip("Back to the prefab");
		}
		else if (canReset && !isFromFile)
		{
			GoRight(button);
			if (ImGui::Button(Icons::Reset, ImVec2(button, 0.0f)))
				SetValue(registry, m_Shown, place, *standard);
			ImGui::SetItemTooltip("Back to the default");
		}

		if (ImGui::BeginPopup("Field"))
		{
			if (!place.Link && ImGui::MenuItem("Copy Value", nullptr, false, place.Type->Saved))
				ImGui::SetClipboardText(VizEngine::WriteComponent(scene, m_Shown.front(), place.Type->Name, field.Name).c_str());
			if (!place.Link && ImGui::MenuItem("Paste Value", nullptr, false, VizEngine::FindComponent(GetClipboard(), field.Name) == place.Type->Name))
				m_Next = [this, &scene, name = field.Name] { VizEngine::ReadComponent(GetClipboard(), "The clipboard", scene, m_Shown, name); };
			if (ImGui::MenuItem("Reset to Default", nullptr, false, canReset))
				SetValue(registry, m_Shown, place, *standard);
			if (field.IsList && ImGui::MenuItem("Remove All Elements"))
				ArrangeLater(scene, place, {});
			DrawShowAsset(scene, place);  // Chapter 72
			if (!place.Link)
				DrawChangeMenu(scene, name);
			ImGui::EndPopup();
		}
		if (isOpen)
			DrawElements(scene, place, theme);
		ImGui::PopID();
	}

	// Chapter 72
	void InspectorPanel::DrawShowAsset(Scene& scene, const FieldPlace& place)
	{
		const std::string id = place.Exists(scene.GetRegistry(), m_Shown.front()) ? GetAssetID(place.Get(scene.GetRegistry(), m_Shown.front())) : "";
		if (id.starts_with("assets/") && ImGui::MenuItem("Show in the Asset Browser"))
			m_Next = [this, id] { ShowAsset(id); };
	}

	// =========================================================================
	// Lists (Chapter 70d)
	// =========================================================================

	static constexpr const char* s_ElementPayload = "Element";
	struct DraggedElement
	{
		ImGuiID List = 0;  // Elements cannot move to another list
		int Number = 0;
	};

	// After the panel, because its other widgets still count on the old list
	void InspectorPanel::ArrangeLater(Scene& scene, const FieldPlace& list, const std::vector<int>& order)
	{
		m_Next = [this, &scene, list, order] { Arrange(scene.GetRegistry(), m_Shown, list, order); };
	}

	void InspectorPanel::DrawElements(Scene& scene, const FieldPlace& list, const Theme& theme)
	{
		// "Add" can have made it longer since the first line
		const int count = CountElements(scene.GetRegistry(), m_Shown.front(), list);
		const ImGuiID id = ImGui::GetID("Elements");
		ImGuiListClipper clipper;  // Only the lines that somebody can see
		clipper.Begin(count);
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
			{
				FieldPlace place = list;
				place.Element = i;
				DrawElement(scene, place, count, id, theme);
			}
		}
	}

	void InspectorPanel::DrawElement(Scene& scene, const FieldPlace& place, int count, unsigned int list, const Theme& theme)
	{
		const int number = place.Element;
		const std::string label = std::to_string(number + (Options.CountFromZero ? 0 : 1));
		const float button = ImGui::GetFrameHeight();
		FieldPlace whole = place;
		whole.Element = -1;
		ImGui::PushID(number);
		ImGui::TableNextRow();
		ImGui::TableNextColumn();

		// The whole cell is the handle
		const ImVec2 corner = ImGui::GetCursorScreenPos();
		ImGui::InvisibleButton("Handle", ImVec2(std::max(1.0f, ImGui::GetContentRegionAvail().x), button));
		const ImU32 color = ImGui::GetColorU32(ImGui::IsItemHovered() || ImGui::IsItemActive() ? ImGuiCol_Text : ImGuiCol_TextDisabled);
		const float left = corner.x + ImGui::GetTreeNodeToLabelSpacing(), top = corner.y + ImGui::GetStyle().FramePadding.y;
		ImGui::GetWindowDrawList()->AddText(ImVec2(left, top), color, Icons::Grip);
		ImGui::GetWindowDrawList()->AddText(ImVec2(left + ImGui::GetFontSize(), top), color, label.c_str());
		if (ImGui::BeginDragDropSource())
		{
			const DraggedElement dragged{ list, number };
			ImGui::SetDragDropPayload(s_ElementPayload, &dragged, sizeof(dragged));
			ImGui::Text("%s %s", ToWords(place.Field->Name).c_str(), label.c_str());
			ImGui::EndDragDropSource();
		}
		if (ImGui::BeginPopupContextItem("Element"))
		{
			std::vector<int> order = MakeOrder(count);
			if (ImGui::MenuItem("Duplicate"))
			{
				order.insert(order.begin() + number, number);
				ArrangeLater(scene, whole, order);
			}
			if (ImGui::MenuItem("Insert Above"))
			{
				order.insert(order.begin() + number, -1);
				ArrangeLater(scene, whole, order);
			}
			if (ImGui::MenuItem("Move to the Top", nullptr, false, number > 0))
				ArrangeLater(scene, whole, MoveInOrder(order, number, 0));
			if (ImGui::MenuItem("Move to the Bottom", nullptr, false, number < count - 1))
				ArrangeLater(scene, whole, MoveInOrder(order, number, count));
			DrawShowAsset(scene, place);  // Chapter 72
			ImGui::EndPopup();
		}

		ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(-(button + ImGui::GetStyle().ItemInnerSpacing.x));
		m_Widgets.Draw(m_Shown, place);
		GoRight(button);
		if (ImGui::Button(Icons::Remove, ImVec2(button, 0.0f)))
		{
			std::vector<int> order = MakeOrder(count);
			order.erase(order.begin() + number);
			ArrangeLater(scene, whole, order);
		}
		ImGui::SetItemTooltip("Remove this element");

		// The upper half of the line stands for the place above, the lower half for the one below
		ImRect line(corner, ImVec2(ImGui::GetItemRectMax().x, corner.y + button));
		line.ClipWith(ImGui::GetCurrentWindow()->InnerClipRect);
		ImGui::PushClipRect(line.Min, line.Max, false);  // Otherwise, only the column with the value would count
		if (ImGui::BeginDragDropTargetCustom(line, ImGui::GetID("Line")))
		{
			const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(s_ElementPayload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
			if (const DraggedElement dragged = payload ? *static_cast<const DraggedElement*>(payload->Data) : DraggedElement(); dragged.List == list && dragged.Number < count)
			{
				const bool isBelow = ImGui::GetMousePos().y > line.GetCenter().y;
				const float edge = isBelow ? line.Max.y : line.Min.y;
				ImGui::GetForegroundDrawList()->AddLine(ImVec2(line.Min.x, edge), ImVec2(line.Max.x, edge), ImGui::GetColorU32(ToColor(theme.Accent)), 2.0f);
				if (payload->IsDelivery())
					ArrangeLater(scene, whole, MoveInOrder(MakeOrder(count), dragged.Number, number + isBelow));
			}
			ImGui::EndDragDropTarget();
		}
		ImGui::PopClipRect();
		ImGui::PopID();
	}

	// =========================================================================
	// Materials (Chapter 70c)
	// =========================================================================

	// Its values look like those of a component, but they belong to a file that others use too
	bool InspectorPanel::DrawMaterial(Scene& scene, const ComponentType& owner, const ComponentField& link, const Theme& theme, bool isSearch)
	{
		const ComponentType& type = VizEngine::GetMaterialType();
		std::vector<const ComponentField*> fields;
		const bool isWhole = !isSearch || PassesSearch(type, nullptr);
		for (const ComponentField& field : type.Fields)
			if (isWhole || PassesSearch(type, &field)) fields.push_back(&field);
		if (fields.empty()) return false;

		const MaterialInfo info = DescribeMaterials(scene, m_Shown, owner, link);
		ImGui::PushID((owner.Name + "." + link.Name).c_str());
		const bool isChanged = std::any_of(info.Files.begin(), info.Files.end(), [this](const std::string& file)
			{ return std::find(m_ChangedMaterials.begin(), m_ChangedMaterials.end(), file) != m_ChangedMaterials.end(); });
		const std::string title = info.Count == 0 ? "Material" : info.Count == 1 ? "Material: " + info.Name : std::to_string(info.Count) + " Materials";
		const bool isOpen = DrawSectionHeader(type.Name, title, isSearch);
		if (ImGui::BeginPopup("Component"))
		{
			if (ImGui::MenuItem("Make Unique", nullptr, false, info.Count > 0))
				m_Next = [this, &scene, &owner, &link] { MakeUnique(scene.GetRegistry(), m_Shown, owner, link); };
			if (ImGui::MenuItem("Back to the File", nullptr, false, isChanged))
				m_Next = [files = info.Files] { for (const std::string& file : files) VizEngine::Assets::RevertMaterials(file); };
			ImGui::SetItemTooltip("Throw away the values that are not saved");
			if (ImGui::MenuItem("Save as Material File...", nullptr, false, info.Count == 1 && CanWriteFiles))
				SaveAsLater(owner, link, info.Name);  // Chapter 72g
			ImGui::EndPopup();
		}
		if (isOpen)
			DrawMaterialPlace(scene, info, isChanged, owner, link, theme);
		ImGui::PopID();

		if (isOpen && info.Count > 0 && ImGui::BeginTable("Fields", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_NoBordersInBody))
		{
			ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.36f);
			ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.64f);
			ImGui::PushID((owner.Name + "." + link.Name).c_str());
			ImGui::BeginDisabled(!info.Fault.empty());
			for (const ComponentField* field : fields)
				DrawField(scene, { &type, field, &owner, &link }, theme);
			ImGui::EndDisabled();
			ImGui::PopID();
			ImGui::EndTable();
		}
		return true;
	}

	// Where the values are saved, and who else gets them
	void InspectorPanel::DrawMaterialPlace(Scene& scene, const MaterialInfo& info, bool isChanged, const ComponentType& owner, const ComponentField& link, const Theme& theme)
	{
		if (info.Count == 0)
		{
			ImGui::TextDisabled("%s", info.Fault.c_str());
			return;
		}
		const std::string place = info.Files.empty() ? "In the scene" : info.Files.size() == 1 ? info.Files[0] : std::to_string(info.Files.size()) + " files";
		ImGui::PushStyleColor(ImGuiCol_Text, ToColor(theme.DimText));
		ImGui::TextWrapped("%s%s", place.c_str(), isChanged ? " (not saved)" : "");
		if (info.Files.size() > 1 && ImGui::BeginItemTooltip())
		{
			for (const std::string& file : info.Files) ImGui::TextUnformatted(file.c_str());
			ImGui::EndTooltip();
		}
		if (!info.Fault.empty())
			ImGui::TextWrapped("%s", info.Fault.c_str());
		ImGui::AlignTextToFramePadding();
		if (info.Users.size() > 1)
			ImGui::Text("Used by %zu entities", info.Users.size());
		else
			ImGui::TextUnformatted("Used only here");
		ImGui::PopStyleColor();
		if (info.Users.size() > 1 && ImGui::BeginItemTooltip())
		{
			for (size_t i = 0; i < info.Users.size() && i < 20; i++)
				ImGui::TextUnformatted(GetName(scene, info.Users[i]).c_str());
			if (info.Users.size() > 20)
				ImGui::Text("and %zu more", info.Users.size() - 20);
			ImGui::EndTooltip();
		}

		// Chapter 72g
		const bool canWrite = info.Files.empty() || !info.Fault.empty();  // A material file is one already
		if (canWrite && info.Count == 1 && CanWriteFiles)
		{
			ImGui::SameLine();
			if (ImGui::Button("Save as File..."))
				SaveAsLater(owner, link, info.Name);
			ImGui::SetItemTooltip("A material file that all scenes can use");
		}

		// If all users are selected, there is nobody to be different from. But a file can have users in other scenes
		if (info.Files.empty() && info.Users.size() <= m_Shown.size()) return;
		ImGui::SameLine();
		if (ImGui::Button("Make Unique"))
			m_Next = [this, &scene, &owner, &link] { MakeUnique(scene.GetRegistry(), m_Shown, owner, link); };
		ImGui::SetItemTooltip("A material of its own, in the scene. The others keep the old one");
	}

	// =========================================================================
	// Material files (Chapter 72g)
	// =========================================================================

	// What was clicked last. Undo brings back the selection too, but nobody has clicked
	void InspectorPanel::ChooseTarget(const Selection& selection)
	{
		if (!m_LastSelection.IsSame(selection))
			m_Clicked.clear();
		m_LastSelection = selection;
		m_Materials.Set(m_IsLocked ? m_LockedMaterials : m_Clicked);
		m_Materials.Update();
		if (m_Materials.IsEmpty())
		{
			m_DrawnMaterial = nullptr;  // It counts as a user
			m_Drawn.clear();
			m_Studio.Clear();
		}
	}

	void InspectorPanel::Rename(const NewNames& names)
	{
		for (auto* ids : { &m_Clicked, &m_LockedMaterials })
			for (std::string& id : *ids) id = GetNewName(id, names);
		m_Materials.Rename(names);
	}

	void InspectorPanel::DrawMaterialFiles(Scene& scene, const Theme& theme)
	{
		const std::vector<std::string>& ids = m_Materials.GetIDs();
		const ComponentType& owner = ChosenMaterials::GetOwner();
		const ComponentField& link = ChosenMaterials::GetLink();
		const MaterialInfo info = DescribeMaterials(m_Materials.GetScene(), m_Shown, owner, link);
		std::vector<std::string> changed;
		for (const std::string& file : info.Files)
			if (std::find(m_ChangedMaterials.begin(), m_ChangedMaterials.end(), file) != m_ChangedMaterials.end()) changed.push_back(file);

		ImGui::PushID(ids.front().c_str());
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(Icons::Palette);
		ImGui::SameLine();
		ImGui::TextUnformatted(ids.size() == 1 ? info.Name.c_str() : (std::to_string(ids.size()) + " materials").c_str());
		ImGui::PushStyleColor(ImGuiCol_Text, ToColor(theme.DimText));
		if (ids.size() == 1)
			ImGui::TextWrapped("%s%s", ids.front().c_str(), changed.empty() ? "" : " (not saved)");
		const size_t users = FindMaterialUsers(scene, ids).size();
		if (users == 0)
			ImGui::TextWrapped("Nobody in this scene uses %s", ids.size() == 1 ? "it" : "them");
		else
			ImGui::TextWrapped("Used by %zu %s in this scene", users, users == 1 ? "entity" : "entities");
		if (!info.Fault.empty())
			ImGui::TextWrapped("%s", info.Fault.c_str());
		ImGui::PopStyleColor();

		if (info.Fault.empty())
		{
			ImGui::BeginDisabled(changed.empty());
			ImGui::BeginDisabled(!CanWriteFiles);
			if (ImGui::Button("Save"))
				for (const std::string& file : changed) VizEngine::Assets::SaveMaterials(file);
			ImGui::EndDisabled();
			ImGui::SetItemTooltip("Only this. Save Scene saves everything");
			ImGui::SameLine();
			if (ImGui::Button("Back to the File"))
				for (const std::string& file : changed) VizEngine::Assets::RevertMaterials(file);
			ImGui::SetItemTooltip("Throw away the values that are not saved");
			ImGui::EndDisabled();
			ImGui::SameLine();
		}
		if (ids.size() == 1 && CanWriteFiles)
		{
			if (ImGui::Button("Save as File..."))
				SaveAsLater(owner, link, info.Name);
			ImGui::SetItemTooltip("A new material file with these values");
		}
		else
			ImGui::NewLine();

		if (ImGui::BeginChild("Components"))
		{
			DrawPreview(ids.front());
			const ComponentType& type = VizEngine::GetMaterialType();
			ImGui::BeginDisabled(!info.Fault.empty());
			if (ImGui::BeginTable("Fields", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_NoBordersInBody))
			{
				ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.36f);
				ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.64f);
				for (const ComponentField& field : type.Fields)
					if (PassesSearch(type, &field)) DrawField(m_Materials.GetScene(), { &type, &field, &owner, &link }, theme);
				ImGui::EndTable();
			}
			ImGui::EndDisabled();
		}
		ImGui::EndChild();
		ImGui::PopID();
	}

	// The studio of Chapter 72b, but its scene stays, so every change is visible at once
	void InspectorPanel::DrawPreview(const std::string& id)
	{
		if (Options.Preview == InspectorOptions::NoPreview) return;
		static constexpr const char* shapes[] = { MaterialBall, "builtin/cube", "builtin/plane/2/1" };
		const char* shape = shapes[Options.Preview];
		const auto material = VizEngine::Assets::GetMaterial(id);
		const std::string wanted = id + " " + shape;
		if (wanted != m_Drawn || material != m_DrawnMaterial || (m_PreviewFault.empty() && !m_Studio.IsFilled()))
		{
			m_Drawn = wanted;
			m_DrawnMaterial = material;
			m_PreviewFault = m_Studio.Fill(id, shape);
		}
		if (!m_PreviewFault.empty()) return;  // The text above the preview says why
		m_Studio.Look(m_Angle);

		const float side = std::min(ImGui::GetContentRegionAvail().x, Options.PreviewSize * ImGui::GetFontSize());
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 0.5f * (ImGui::GetContentRegionAvail().x - side));
		const ImVec2 corner = ImGui::GetCursorScreenPos();
		if (const auto& picture = m_Studio.GetPicture())
			DrawPicture(*picture, corner, ImVec2(side, side));
		ImGui::InvisibleButton("##Preview", ImVec2(side, side));
		if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f))
		{
			m_HasTurned = true;
			m_Angle.Turn(-0.7f * ImGui::GetIO().MouseDelta.x, 0.7f * ImGui::GetIO().MouseDelta.y);
		}
		if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
			m_Angle = {};
		if (ImGui::IsItemHovered())
			ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
		if (!m_HasTurned)  // It covers what they want to see
			ImGui::SetItemTooltip("Drag: turn. Double click: back to the front. Right click: another shape");
		ImGui::OpenPopupOnItemClick("Shape", ImGuiPopupFlags_MouseButtonRight);
		if (!ImGui::BeginPopup("Shape")) return;
		for (const auto& [value, name] : { std::pair<int, const char*>{ InspectorOptions::Ball, "Ball" }, { InspectorOptions::Cube, "Cube" }, { InspectorOptions::Plane, "Plane" } })
			if (ImGui::MenuItem(name, nullptr, Options.Preview == value)) Options.Preview = value;
		ImGui::EndPopup();
	}

	void InspectorPanel::SaveAsLater(const ComponentType& owner, const ComponentField& link, const std::string& name)
	{
		m_NewOwner = owner.Name;
		m_NewLink = link.Name;
		m_Place.Open("assets/materials", name, ".material");
		m_IsPlaceNew = true;
	}

	void InspectorPanel::DrawSaveAs(Scene& scene)
	{
		if (std::exchange(m_IsPlaceNew, false))
			ImGui::OpenPopup("Save as Material File");
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetWorkCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		if (!ImGui::BeginPopupModal("Save as Material File", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) return;

		m_Place.Draw();
		const bool canSave = m_Place.IsValid() && !m_Place.Exists();
		ImGui::BeginDisabled(!canSave);
		const bool isDone = ImGui::Button("Save") || (canSave && ImGui::IsKeyPressed(ImGuiKey_Enter, false));
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool isCancelled = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape, false);

		// By name, because a new build of the game can come while the question is open
		const ComponentType* owner = VizEngine::ComponentRegistry::Find(m_NewOwner);
		const ComponentField* link = nullptr;
		for (size_t i = 0; owner && i < owner->Fields.size(); i++)
			if (owner->Fields[i].Name == m_NewLink) link = &owner->Fields[i];
		const bool isGone = !link || m_Shown.empty() || !owner->Has(scene.GetRegistry(), m_Shown.front());
		if (isDone && !isGone && SaveMaterialAs(scene, m_Shown, *owner, *link, m_Place.GetPath()) && !m_Materials.IsEmpty())
			(m_IsLocked ? m_LockedMaterials : m_Clicked).assign(1, m_Place.GetPath());  // The new one takes the place of the old one here
		if (isDone || isCancelled || isGone)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	// =========================================================================
	// Copies of prefabs (Chapter 70b)
	// =========================================================================

	bool InspectorPanel::HasChange(const std::string& value) const
	{
		const auto change = m_Changed.lower_bound(value);  // The value itself, or the first one that begins with it
		return change != m_Changed.end() && (change->first == value || change->first.starts_with(value + "."));
	}

	void InspectorPanel::Revert(Scene& scene, const std::string& value)
	{
		// At the end, because a component can go or come
		m_Next = [this, &scene, value]
		{
			for (const auto& [name, entities] : m_Changed)
			{
				if (name != value && !name.starts_with(value + ".")) continue;
				for (entt::entity entity : entities) VizEngine::RevertValue(scene, entity, name);
			}
		};
	}

	void InspectorPanel::DrawChangeMenu(Scene& scene, const std::string& value)
	{
		if (!HasChange(value)) return;
		ImGui::Separator();
		if (ImGui::MenuItem("Revert to Prefab"))
			Revert(scene, value);
		if (m_Shown.size() == 1)
			DrawApplyMenu(scene, { m_Shown.front(), GetName(scene, m_Shown.front()), value, {} });
		else
		{
			ImGui::BeginDisabled();
			ImGui::MenuItem("Apply to");
			ImGui::EndDisabled();
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
				ImGui::SetTooltip("Only for one entity, because each can have another value");
		}
	}

	// One file for each copy around the entity, from the inside to the outside
	void InspectorPanel::DrawApplyMenu(Scene& scene, const ChangeLine& change)
	{
		if (!ImGui::BeginMenu("Apply to")) return;
		for (entt::entity copy : VizEngine::GetPrefabCopies(scene, change.Entity))
		{
			const std::string fault = change.Value.empty() ? "" : VizEngine::CheckApply(scene, change.Entity, copy, change.Value);
			if (ImGui::MenuItem(VizEngine::GetPrefabPath(scene, copy).c_str(), nullptr, false, fault.empty()))
				m_Next = [this, change, copy] { m_Apply(change, copy); };
			if (!fault.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
				ImGui::SetTooltip("%s", fault.c_str());
		}
		ImGui::EndMenu();
	}

	// Components that the prefab has, and these entities do not
	void InspectorPanel::DrawRemoved(Scene& scene, const Theme& theme)
	{
		for (const auto& [name, entities] : m_Changed)
		{
			const ComponentType* type = VizEngine::ComponentRegistry::Find(name);
			if (!type || !type->InInspector || type->Has(scene.GetRegistry(), entities.front())) continue;
			ImGui::PushID(name.c_str());
			DrawMark(theme);
			ImGui::AlignTextToFramePadding();
			ImGui::TextDisabled("%s (removed)", ToWords(name).c_str());
			ImGui::SetItemTooltip("The prefab has this component");
			ImGui::OpenPopupOnItemClick("Removed", ImGuiPopupFlags_MouseButtonRight);
			GoRight(ImGui::GetFrameHeight());
			if (ImGui::Button(Icons::Reset, ImVec2(ImGui::GetFrameHeight(), 0.0f)))
				Revert(scene, name);
			ImGui::SetItemTooltip("Bring it back, as in the prefab");
			if (ImGui::BeginPopup("Removed"))
			{
				DrawChangeMenu(scene, name);
				ImGui::EndPopup();
			}
			ImGui::PopID();
		}
	}

	// Everything that is different in the whole copy, also at other parts
	void InspectorPanel::DrawChangeList(Scene& scene, const PartChangeMap& changes)
	{
		const std::vector<entt::entity> copies = m_Shown.size() == 1 ? VizEngine::GetPrefabCopies(scene, m_Shown.front()) : Entities();
		if (copies.empty()) return;
		const entt::entity root = copies.back();
		const std::vector<ChangeLine> lines = ListChanges(scene, root, changes);

		// Always there, so that the values below do not jump with the first change
		const std::string text = lines.empty() ? "No changes in this copy" : lines.size() == 1 ? "1 change in this copy" : std::to_string(lines.size()) + " changes in this copy";
		ImGui::BeginDisabled(lines.empty());
		if (ImGui::SmallButton((text + "###Changes").c_str()))
			ImGui::OpenPopup("Changes");
		ImGui::EndDisabled();
		if (!ImGui::BeginPopup("Changes")) return;

		ImGui::Text("%s, a copy of %s", GetName(scene, root).c_str(), VizEngine::GetPrefabPath(scene, root).c_str());
		const float button = ImGui::GetFrameHeight();
		size_t rows = lines.size();  // And one for each entity
		for (size_t i = 0; i < lines.size(); i++) rows += i == 0 || lines[i - 1].Entity != lines[i].Entity;
		const ImVec2 size(26.0f * ImGui::GetFontSize(), static_cast<float>(std::min<size_t>(rows, 16)) * ImGui::GetFrameHeightWithSpacing());
		if (ImGui::BeginChild("List", size))
		{
			for (size_t i = 0; i < lines.size(); i++)
			{
				const ChangeLine& change = lines[i];
				ImGui::PushID(static_cast<int>(i));
				const bool isGone = change.Value.empty();
				if (i == 0 || lines[i - 1].Entity != change.Entity)
				{
					ImGui::AlignTextToFramePadding();
					if (ImGui::Selectable((std::string(GetIcon(scene, change.Entity)) + "  " + GetName(scene, change.Entity)).c_str()))
						m_Next = [this, change] { m_Widgets.Show(change.Entity); };
				}
				ImGui::Indent();
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted((isGone ? change.Name + " is gone" : DescribeValue(change.Value)).c_str());
				if (!isGone && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
				{
					const VizEngine::ValueTexts texts = VizEngine::GetValueTexts(scene, change.Entity, root, change.Value);
					if (!texts.InFile.empty() || !texts.InCopy.empty())
						ImGui::SetTooltip("In the prefab: %s\nHere: %s", texts.InFile.c_str(), texts.InCopy.c_str());
				}
				GoRight(2.0f * button + ImGui::GetStyle().ItemInnerSpacing.x);
				if (ImGui::Button(Icons::Reset, ImVec2(button, 0.0f)))
				{
					if (isGone) m_Next = [&scene, change] { VizEngine::RestorePart(scene, change.Entity, change.Gone); };
					else m_Next = [&scene, change] { VizEngine::RevertValue(scene, change.Entity, change.Value); };
				}
				ImGui::SetItemTooltip("%s", isGone ? "Bring it back, with everything below" : "Back to the prefab");
				ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
				if (ImGui::Button(Icons::Menu, ImVec2(button, 0.0f)))
					ImGui::OpenPopup("Change");
				if (ImGui::BeginPopup("Change"))
				{
					DrawApplyMenu(scene, change);
					ImGui::EndPopup();
				}
				ImGui::Unindent();
				ImGui::PopID();
			}
		}
		ImGui::EndChild();
		if (ImGui::Button("Revert All"))
			m_Next = [&scene, root] { VizEngine::RevertPrefab(scene, root); };
		if (lines.empty())
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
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
			.Field("Count from Zero", &InspectorOptions::CountFromZero).Help("The first element of a list has the number 0, as in the code")
			.Field("Pictures", &InspectorOptions::Pictures).Help("Of meshes, materials, textures, skies, prefabs and scenes, in fields and lists")
			.Choice("Preview", &InspectorOptions::Preview, { "Ball", "Cube", "Plane", "None" }).Help("The shape for a material that was clicked in the asset browser")
			.Field("Size of the Preview", &InspectorOptions::PreviewSize, { 6.0f, 40.0f }).Help("In letters")
			.Hidden("Closed", &InspectorOptions::Closed);
	}
}
