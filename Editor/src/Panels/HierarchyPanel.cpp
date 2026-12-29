// Editor/src/Panels/HierarchyPanel.cpp

#include "HierarchyPanel.h"
#include "AssetDrag.h"
#include "Core/SceneEditing.h"
#include "Icons.h"

#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/Inspector.h>
#include <VizEngine/GUI/UIManager.h>

#include <imgui.h>
#include <imgui_internal.h>  // FocusItem(), BeginDragDropTargetCustom()

#include <algorithm>
#include <iterator>
#include <utility>

namespace Editor
{
	using VizEngine::Scene;

	static ImVec4 ToColor(const glm::vec3& color, float alpha = 1.0f)
	{
		return ImVec4(color.x, color.y, color.z, alpha);
	}

	const char* GetIcon(const Scene& scene, entt::entity entity)
	{
		// What the game says about an entity is more special than what we know. But a copy should look like one
		const EntityKind kind = GetKind(scene, entity);
		if (const char* icon = FindGameIcon(scene, entity); icon && kind != EntityKind::Prefab) return icon;
		switch (kind)
		{
			case EntityKind::Prefab: return Icons::Cubes;
			case EntityKind::Camera: return Icons::Camera;
			case EntityKind::Sun: return Icons::Sun;
			case EntityKind::Light: return Icons::Bulb;
			case EntityKind::Sky: return Icons::Sky;
			case EntityKind::Mesh: return Icons::Cube;
			case EntityKind::Other: return Icons::Component;
			case EntityKind::Empty: break;
		}
		return Icons::Circle;
	}

	// ImGui keeps one number for each line. The entity itself is better than its place in the list, which changes
	static ImGuiSelectionUserData ToUserData(entt::entity entity)
	{
		return static_cast<ImGuiSelectionUserData>(entt::to_integral(entity));
	}

	static int FindLine(const std::vector<HierarchyLine>& lines, ImGuiSelectionUserData data)
	{
		const auto line = std::find_if(lines.begin(), lines.end(), [data](const HierarchyLine& each) { return ToUserData(each.Entity) == data; });
		return line != lines.end() ? static_cast<int>(line - lines.begin()) : -1;
	}

	// =========================================================================
	// The Panel
	// =========================================================================

	void HierarchyPanel::Draw(bool& isOpen, Scene& scene, Selection& selection, Visibility& visibility, const Theme& theme, const PartChangeMap& changes)
	{
		if (!isOpen) return;
		if (!ImGui::Begin(Name, &isOpen))
		{
			ImGui::End();
			return;
		}
		DrawTop(scene, selection);
		m_Lines = ListLines(scene, Options, m_Open, m_Search);

		const float bottom = ImGui::GetTextLineHeightWithSpacing();
		m_Hovered = entt::null;
		m_Changes = &changes;
		m_Visibility = &visibility;
		CountChanges(scene, changes);
		DrawLines(scene, selection, theme);
		if (const auto next = std::exchange(m_Next, {})) next();

		// Not inside the list, because a command can delete the entity whose line is drawn right now (Chapter 69b)
		if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
		{
			m_IsMenuOnLine = m_Hovered != entt::null;
			ImGui::OpenPopup("Menu");
		}
		if (ImGui::BeginPopup("Menu"))
		{
			DrawMenu(m_IsMenuOnLine);
			ImGui::EndPopup();
		}
		ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - bottom + ImGui::GetStyle().ItemSpacing.y);

		// The search can hide some of the selected ones, so the number is always there
		const size_t count = scene.GetRegistry().view<VizEngine::Identity>().size();
		ImGui::TextDisabled("%zu entities, %zu selected", count, selection.GetCount());
		ImGui::End();
	}

	void HierarchyPanel::DrawTop(Scene& scene, const Selection& selection)
	{
		const float button = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;
		ImGui::SetNextItemWidth(-button);
		const bool wasSearch = m_Search[0] != '\0';
		ImGui::InputTextWithHint("##Search", "Search name or component", m_Search, sizeof(m_Search), ImGuiInputTextFlags_EscapeClearsAll);

		// What the search has found is probably in a closed branch
		if (wasSearch && m_Search[0] == '\0' && Options.Follow)
		{
			OpenTo(scene, selection.GetMain(), m_Open);
			m_ScrollToMain = true;
		}

		ImGui::SameLine();
		if (ImGui::Button(Icons::Options, ImVec2(ImGui::GetFrameHeight(), 0.0f)))
			ImGui::OpenPopup("Options");
		ImGui::SetItemTooltip("Options, also in the preferences");
		if (ImGui::BeginPopup("Options"))
		{
			VizEngine::FieldFile fields{ std::filesystem::path() };  // Only for the names, as in Appearance::DrawTheme()
			DescribeOptions(fields);
			for (const VizEngine::ComponentField& field : fields.GetGroups()[0].Type.Fields)
			{
				ImGui::SetNextItemWidth(8.0f * ImGui::GetFontSize());
				VizEngine::DrawField(VizEngine::Engine::Get().GetUIManager(), field, field.Get(&Options));
			}
			ImGui::EndPopup();
		}
	}

	void HierarchyPanel::DrawLines(Scene& scene, Selection& selection, const Theme& theme)
	{
		ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_NoPadOuterX;
		if (Options.Stripes)
			flags |= ImGuiTableFlags_RowBg;
		if (Options.ShowKind)
			flags |= ImGuiTableFlags_Resizable;
		const ImVec2 size(0.0f, -ImGui::GetTextLineHeightWithSpacing());
		if (!ImGui::BeginTable("Entities", 4, flags, size)) return;

		ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthFixed | (Options.ShowKind ? 0 : ImGuiTableColumnFlags_Disabled),
			4.2f * ImGui::GetFontSize());
		for (const char* name : { "Eye", "Lock" })  // Chapter 71c
			ImGui::TableSetupColumn(name, ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoResize, 1.2f * ImGui::GetFontSize());

		// ImGui knows the rules for mouse and keyboard, we have the selection. Both sides only exchange requests
		const ImGuiMultiSelectIO* io = ImGui::BeginMultiSelect(ImGuiMultiSelectFlags_ClearOnEscape | ImGuiMultiSelectFlags_ClearOnClickVoid
			| ImGuiMultiSelectFlags_SelectOnClickRelease,  // Else the inspector would lose the field where something is dropped (Chapter 70)
			static_cast<int>(selection.GetCount()), static_cast<int>(m_Lines.size()));
		// When the keyboard goes into the text field of a line, ImGui clears the selection. We keep it (Chapter 69b)
		if (m_Renamed == entt::null || ImGui::GetCurrentContext()->NavJustMovedToId == 0)
			ApplyRequests(selection, *io);

		const float padding = std::max(0.0f, 0.5f * (Options.RowHeight - 1.0f) * ImGui::GetFontSize());
		ImGui::PushStyleVarY(ImGuiStyleVar_FramePadding, padding);
		ImGui::PushStyleVarY(ImGuiStyleVar_CellPadding, 0.0f);
		ImGui::PushStyleVarY(ImGuiStyleVar_ItemSpacing, 0.0f);

		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_Lines.size()));
		const auto include = [&](int index)
		{
			if (index >= 0)
				clipper.IncludeItemByIndex(index);
		};
		include(FindLine(m_Lines, io->RangeSrcItem));  // Shift starts from it, also if nobody sees it
		if (m_ScrollToMain)
			include(FindLine(m_Lines, ToUserData(selection.GetMain())));
		if (m_Focus != entt::null)
			include(FindLine(m_Lines, ToUserData(m_Focus)));
		if (m_Renamed != entt::null)
			include(FindLine(m_Lines, ToUserData(m_Renamed)));

		m_DropFault = std::exchange(m_NextDropFault, "");
		if (const ImGuiPayload* dragged = ImGui::GetDragDropPayload(); m_DropFault.empty() && dragged && dragged->IsDataType(EntityPayload))
			m_DropFault = TakeDropFault();  // From the asset browser (Chapter 72h)
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
				DrawLine(scene, selection, theme, i);
		}
		m_ScrollToMain = false;
		ImGui::PopStyleVar(3);

		ApplyRequests(selection, *ImGui::EndMultiSelect());

		// Near an edge, a dragged entity moves the list
		const ImGuiPayload* payload = ImGui::GetDragDropPayload();
		if (payload && (payload->IsDataType(EntityPayload) || payload->IsDataType(AssetPayload)))
		{
			const float edge = 2.0f * ImGui::GetFontSize();
			const float top = ImGui::GetMousePos().y - ImGui::GetWindowPos().y;
			const float bottom = ImGui::GetWindowHeight() - top;
			const float step = 20.0f * ImGui::GetFontSize() * ImGui::GetIO().DeltaTime;
			if (top < edge)
				ImGui::SetScrollY(std::max(0.0f, ImGui::GetScrollY() - step));
			else if (bottom < edge)
				ImGui::SetScrollY(std::min(ImGui::GetScrollMaxY(), ImGui::GetScrollY() + step));
		}
		const float end = ImGui::GetCurrentTable()->RowPosY2;  // Of the last line
		ImGui::EndTable();
		DropBelowAll(scene, theme, end);
	}

	void HierarchyPanel::ApplyRequests(Selection& selection, const ImGuiMultiSelectIO& io) const
	{
		for (const ImGuiSelectionRequest& request : io.Requests)
		{
			if (request.Type == ImGuiSelectionRequestType_SetAll)
			{
				selection.Clear();
				for (const HierarchyLine& line : m_Lines)
				{
					if (request.Selected && line.IsMatch)
						selection.Add(line.ID);
				}
				continue;
			}

			// The one that was clicked comes last, so that it becomes the main one
			int first = FindLine(m_Lines, request.RangeFirstItem);
			int last = FindLine(m_Lines, request.RangeLastItem);
			if (first < 0 || last < 0) continue;
			const int step = request.RangeDirection < 0 ? -1 : 1;
			if (step < 0)
				std::swap(first, last);
			for (int i = first; i != last + step; i += step)
			{
				if (request.Selected)
					selection.Add(m_Lines[i].ID);
				else
					selection.Remove(m_Lines[i].ID);
			}
		}
	}

	// =========================================================================
	// One Line
	// =========================================================================

	void HierarchyPanel::DrawLine(Scene& scene, Selection& selection, const Theme& theme, int index)
	{
		const HierarchyLine line = m_Lines[index];
		const entt::registry& registry = scene.GetRegistry();
		ImGui::PushID(static_cast<int>(entt::to_integral(line.Entity)));
		ImGui::TableNextRow();
		ImGui::TableNextColumn();

		const float left = ImGui::GetCursorScreenPos().x;
		const float indent = ImGui::GetStyle().IndentSpacing;
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + line.Depth * indent);

		// The node has no text, because the icon has another color than the name
		ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_NoTreePushOnOpen
			| ImGuiTreeNodeFlags_SpanAllColumns | ImGuiTreeNodeFlags_AllowOverlap | ImGuiTreeNodeFlags_FramePadding;
		if (!line.HasChildren)
			flags |= ImGuiTreeNodeFlags_Leaf;
		if (selection.Contains(line.ID))
			flags |= ImGuiTreeNodeFlags_Selected;
		ImGui::SetNextItemOpen(line.IsOpen);
		ImGui::SetNextItemSelectionUserData(ToUserData(line.Entity));
		ImGui::TreeNodeEx("##Line", flags);

		const bool isHovered = ImGui::IsItemHovered();
		if (isHovered)
			m_Hovered = line.Entity;

		// A search opens its branches itself
		if (ImGui::IsItemToggledOpen() && m_Search[0] == '\0')
		{
			if (ImGui::GetIO().KeyAlt)
				OpenBranch(scene, line.Entity, m_Open, !line.IsOpen);
			else if (line.IsOpen)
				m_Open.erase(line.ID);
			else
				m_Open.insert(line.ID);
		}

		// ImGui closes a branch with the left arrow. If there is nothing to close, we go to the parent
		if (ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_LeftArrow) && !(line.IsOpen && line.HasChildren))
		{
			const auto parent = std::find_if(std::make_reverse_iterator(m_Lines.begin() + index), m_Lines.rend(),
				[&line](const HierarchyLine& other) { return other.Depth < line.Depth; });
			if (parent != m_Lines.rend())
			{
				m_Focus = parent->Entity;
				selection.Clear();
				selection.Add(parent->ID);
			}
		}
		if (m_Focus == line.Entity)
		{
			ImGui::FocusItem();
			m_Focus = entt::null;
		}
		if (m_ScrollToMain && line.Entity == selection.GetMain())
			ImGui::SetScrollHereY();

		if (ImGui::BeginDragDropSource())
		{
			// One of the selected lines takes all of them along
			std::vector<entt::entity> dragged = { line.Entity };
			if (selection.Contains(line.ID))
				dragged = selection.GetOutermost(scene);
			ImGui::SetDragDropPayload(EntityPayload, dragged.data(), dragged.size() * sizeof(entt::entity));
			if (dragged.size() > 1)
				ImGui::Text("%zu entities", dragged.size());
			else
				ImGui::TextUnformatted(GetName(scene, line.Entity).c_str());
			if (!m_DropFault.empty())
			{
				ImGui::PushTextWrapPos(20.0f * ImGui::GetFontSize());
				ImGui::TextColored(ToColor(theme.Error), "%s", m_DropFault.c_str());
				ImGui::PopTextWrapPos();
			}
			ImGui::EndDragDropSource();
		}
		DropOnLine(scene, theme, line);

		if (Options.ShowGuides)
		{
			const float top = ImGui::GetItemRectMin().y;
			const float bottom = ImGui::GetItemRectMax().y;
			for (int depth = 0; depth < line.Depth; depth++)
			{
				const float x = left + depth * indent + ImGui::GetStyle().FramePadding.x + 0.5f * ImGui::GetFontSize();
				ImGui::GetWindowDrawList()->AddLine(ImVec2(x, top), ImVec2(x, bottom), ImGui::GetColorU32(ImGuiCol_TreeLines));
			}
		}

		// What the scene does not own has the color of the accent, what does nothing is dim
		glm::vec3 color = theme.Text;
		if (registry.all_of<VizEngine::PrefabCopy>(line.Entity))
			color = theme.Accent;
		else if (registry.all_of<VizEngine::PrefabPart>(line.Entity))
			color = glm::mix(theme.Text, theme.Accent, 0.6f);
		if (!line.IsMatch || !scene.IsActive(line.Entity))
			color = theme.DimText;
		if (VizEngine::IsPrefabMissing(scene, line.Entity))
			color = theme.Error;

		if (Options.ShowIcons)
		{
			// The icons are not equally wide, but the names begin at the same place
			const char* icon = GetIcon(scene, line.Entity);
			const float width = 1.5f * ImGui::GetFontSize();
			ImGui::SameLine(0.0f, 0.0f);
			const ImVec2 place = ImGui::GetCursorScreenPos();
			ImGui::GetWindowDrawList()->AddText(
				ImVec2(place.x + 0.5f * (width - ImGui::CalcTextSize(icon).x), place.y + ImGui::GetStyle().FramePadding.y),
				ImGui::GetColorU32(ToColor(color, 0.8f)), icon);
			ImGui::Dummy(ImVec2(width, 0.0f));
		}
		ImGui::SameLine(0.0f, Options.ShowIcons ? 0.3f * ImGui::GetFontSize() : 0.0f);
		if (m_Renamed == line.Entity)
			DrawNameField(scene, line.Entity);
		else
		{
			ImGui::PushStyleColor(ImGuiCol_Text, ToColor(color));
			ImGui::TextUnformatted(GetName(scene, line.Entity).c_str());
			ImGui::PopStyleColor();
		}
		if (Options.ShowChanges)
			DrawMark(theme, line);
		if (Options.ShowCount && line.HasChildren)
		{
			ImGui::SameLine();
			ImGui::TextDisabled("%d", CountBelow(scene, line.Entity));
		}

		if (ImGui::TableNextColumn())
		{
			ImGui::AlignTextToFramePadding();
			ImGui::TextDisabled("%s", GetKindName(scene, line.Entity).c_str());
		}
		for (Mark mark : { Mark::Hidden, Mark::Locked })
		{
			ImGui::TableNextColumn();
			DrawVisibility(mark, scene, selection, theme, line.Entity, isHovered);
		}
		ImGui::PopID();
	}

	// Chapter 69c
	void HierarchyPanel::CountChanges(Scene& scene, const PartChangeMap& changes)
	{
		m_ChangesInside.clear();
		for (const auto& [id, change] : changes)
		{
			const entt::entity entity = scene.Find(id);
			for (entt::entity copy : VizEngine::GetPrefabCopies(scene, entity))
				m_ChangesInside[copy] += copy == entity ? static_cast<int>(change.Gone.size()) : 1;
		}
	}

	void HierarchyPanel::DrawMark(const Theme& theme, const HierarchyLine& line) const
	{
		const auto change = m_Changes->find(line.ID);
		const auto inside = m_ChangesInside.find(line.Entity);
		const bool isChanged = change != m_Changes->end() && !change->second.Values.empty();
		const bool isChangedInside = inside != m_ChangesInside.end() && inside->second > 0;
		if (!isChanged && !isChangedInside) return;

		// Filled: this entity is different from the prefab. Only a ring: something below it is
		ImGui::SameLine();
		const float size = ImGui::GetFontSize();
		const ImVec2 place = ImGui::GetCursorScreenPos();
		const ImVec2 center(place.x + 0.5f * size, place.y + 0.5f * ImGui::GetFrameHeight());
		const ImU32 color = ImGui::GetColorU32(ToColor(theme.Accent));
		if (isChanged)
			ImGui::GetWindowDrawList()->AddCircleFilled(center, 0.2f * size, color);
		else
			ImGui::GetWindowDrawList()->AddCircle(center, 0.2f * size, color, 0, 0.1f * size);
		ImGui::Dummy(ImVec2(size, ImGui::GetFrameHeight()));
		if (!ImGui::BeginItemTooltip()) return;

		if (isChanged)
			ImGui::TextUnformatted("Different from the prefab:");
		if (change != m_Changes->end())
		{
			for (const std::string& value : change->second.Values)
				ImGui::BulletText("%s", value.c_str());
		}
		if (isChangedInside)
			ImGui::Text("%d changed below", inside->second);
		if (change != m_Changes->end())
		{
			for (const VizEngine::GonePart& part : change->second.Gone)
				ImGui::BulletText("%s is gone", part.Name.c_str());
		}
		ImGui::EndTooltip();
	}

	// Chapter 69b
	bool HierarchyPanel::HasLine(Scene& scene, entt::entity entity) const
	{
		return FindLine(ListLines(scene, Options, m_Open, m_Search), ToUserData(entity)) >= 0;
	}

	void HierarchyPanel::ShowMain(Scene& scene, const Selection& selection)
	{
		if (!HasLine(scene, selection.GetMain()))
			m_Search[0] = '\0';
		if (!Options.Follow) return;
		OpenTo(scene, selection.GetMain(), m_Open);
		m_ScrollToMain = true;
		m_Focus = selection.GetMain();  // The arrow keys go on from here
	}

	void HierarchyPanel::StartRenaming(Scene& scene, entt::entity entity)
	{
		m_Renamed = entity;
		m_IsRenamingNew = true;
		m_NewName = GetName(scene, entity);
		OpenTo(scene, entity, m_Open);
	}

	void HierarchyPanel::DrawNameField(Scene& scene, entt::entity entity)
	{
		const bool isNew = std::exchange(m_IsRenamingNew, false);
		if (isNew)
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth(-FLT_MIN);
		VizEngine::Engine::Get().GetUIManager().InputText("##Name", m_NewName);

		// Enter, or a click somewhere else. Escape has given back the old text already
		if (ImGui::IsItemDeactivated())
		{
			RenameEntity(scene, entity, m_NewName);  // Without a name, the old one stays
			m_Renamed = entt::null;
			if (!ImGui::IsAnyMouseDown())
				m_Focus = entity;  // The arrow keys go on from here
		}
	}

	// Chapter 71c
	void HierarchyPanel::DrawVisibility(Mark mark, Scene& scene, const Selection& selection, const Theme& theme, entt::entity entity, bool isLineHovered)
	{
		const MarkState state = m_Visibility->GetState(mark, entity);
		const bool isMarked = IsMarked(state);
		const bool isHiding = mark == Mark::Hidden;

		// The arrow keys should stay in the tree
		ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
		const bool isPressed = ImGui::InvisibleButton(isHiding ? "Eye" : "Lock", ImVec2(1.2f * ImGui::GetFontSize(), ImGui::GetFrameHeight()));
		ImGui::PopItemFlag();
		const bool isHovered = ImGui::IsItemHovered();
		const ImVec2 min = ImGui::GetItemRectMin();
		const ImVec2 max = ImGui::GetItemRectMax();

		if (isHovered && ImGui::BeginTooltip())
		{
			if (state == MarkState::Above)
			{
				entt::entity above = scene.GetParent(entity);
				while (m_Visibility->GetState(mark, above) != MarkState::Own)
					above = scene.GetParent(above);
				ImGui::Text("%s with \"%s\". A click changes both", isHiding ? "Hidden" : "Locked", GetName(scene, above).c_str());
			}
			else if (state == MarkState::Outside)
				ImGui::TextUnformatted("Hidden, because only the selection is visible. Show it too");
			else if (isHiding)
				ImGui::TextUnformatted(isMarked ? "Show it in the viewport" : "Hide it in the viewport. The game does not change");
			else
				ImGui::TextUnformatted(isMarked ? "Let clicks in the viewport find it" : "Clicks in the viewport go through it");
			if (state == MarkState::Below)
				ImGui::TextDisabled(isHiding ? "Something below it is hidden" : "Something below it is locked");
			ImGui::EndTooltip();
		}

		// Nothing in most lines, or the few that matter would be hard to find
		if (state != MarkState::None || isLineHovered || isHovered || Options.AlwaysMarks)
		{
			const char* icon = isHiding ? (isMarked ? Icons::EyeOff : Icons::Eye) : (isMarked ? Icons::Lock : Icons::LockOpen);
			const ImVec2 size = ImGui::CalcTextSize(icon);
			const float alpha = isHovered || state == MarkState::Own ? 1.0f : state == MarkState::None ? 0.4f : 0.6f;
			ImGui::GetWindowDrawList()->AddText(ImVec2(0.5f * (min.x + max.x - size.x), 0.5f * (min.y + max.y - size.y)),
				ImGui::GetColorU32(ToColor(isHovered || state == MarkState::Own ? theme.Text : theme.DimText, alpha)), icon);
		}
		if (!isPressed) return;

		// One of the selected lines changes all of them
		std::vector<entt::entity> entities = { entity };
		if (selection.Contains(scene.GetID(entity)))
			for (entt::entity each : selection.GetEntities(scene))
				if (each != entity)
					entities.push_back(each);
		m_Visibility->Switch(mark, scene, entities);
	}

	// =========================================================================
	// Dragging
	// =========================================================================

	void HierarchyPanel::DropOnLine(Scene& scene, const Theme& theme, const HierarchyLine& line)
	{
		const ImVec2 min = ImGui::GetItemRectMin();
		const ImVec2 max = ImGui::GetItemRectMax();
		if (!ImGui::BeginDragDropTarget()) return;

		// The upper and the lower quarter mean between two lines. That only makes sense if the lines show the order of the scene
		const float part = (ImGui::GetMousePos().y - min.y) / (max.y - min.y);
		const bool canOrder = Options.Order == static_cast<int>(LineOrder::Scene) && m_Search[0] == '\0';
		const bool isAbove = canOrder && part < 0.25f;
		const bool isBelow = canOrder && part > 0.75f;

		entt::entity parent = line.Entity;
		entt::entity before = entt::null;
		if (isAbove)
		{
			parent = scene.GetParent(line.Entity);
			before = line.Entity;
		}
		else if (isBelow && line.IsOpen && line.HasChildren)
			before = scene.GetChildren(line.Entity).front();  // The next line is its first child
		else if (isBelow)
		{
			parent = scene.GetParent(line.Entity);
			before = GetNextSibling(scene, line.Entity);
		}

		if (Drop(scene, parent, before))
		{
			const ImU32 color = ImGui::GetColorU32(ToColor(m_NextDropFault.empty() ? theme.Accent : theme.Error));
			ImDrawList* list = ImGui::GetWindowDrawList();
			ImGui::TablePushBackgroundChannel();  // Across all columns
			if (isAbove || isBelow)
			{
				const float y = isAbove ? min.y : max.y;
				list->AddLine(ImVec2(min.x, y), ImVec2(max.x, y), color, 2.0f);
			}
			else
				list->AddRect(min, max, color, 0.0f, 0, 2.0f);
			ImGui::TablePopBackgroundChannel();
		}
		ImGui::EndDragDropTarget();
	}

	// The empty space under the last line: no parent, and the last place
	void HierarchyPanel::DropBelowAll(Scene& scene, const Theme& theme, float top)
	{
		const ImRect rest(ImVec2(ImGui::GetItemRectMin().x, top), ImGui::GetItemRectMax());  // The last item is the whole table
		if (rest.GetHeight() <= 0.0f || !ImGui::BeginDragDropTargetCustom(rest, ImGui::GetID("Rest"))) return;
		if (Drop(scene, entt::null, entt::null))
		{
			ImGui::GetWindowDrawList()->AddLine(rest.Min, ImVec2(rest.Max.x, rest.Min.y),
				ImGui::GetColorU32(ToColor(m_NextDropFault.empty() ? theme.Accent : theme.Error)), 2.0f);
		}
		ImGui::EndDragDropTarget();
	}

	// True as long as the entities are over this place
	bool HierarchyPanel::Drop(Scene& scene, entt::entity parent, entt::entity before)
	{
		const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(EntityPayload,
			ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
		if (!payload) return DropAssets(scene, parent, before);  // Chapter 72

		// The scene can come again while somebody drags
		const auto* first = static_cast<const entt::entity*>(payload->Data);
		std::vector<entt::entity> entities(first, first + payload->DataSize / sizeof(entt::entity));
		std::erase_if(entities, [&](entt::entity entity) { return !scene.GetRegistry().valid(entity); });
		m_NextDropFault = CheckMove(scene, entities, parent, before);
		if (payload->IsDelivery() && m_NextDropFault.empty())
		{
			MoveEntities(scene, entities, parent, before, Options.KeepPlace);
			if (parent != entt::null && Options.Follow)
				m_Open.insert(scene.GetID(parent));
		}
		return true;
	}

	// Chapter 72
	bool HierarchyPanel::DropAssets(Scene& scene, entt::entity parent, entt::entity before)
	{
		std::vector<std::string> assets = GetDraggedAssets();
		std::erase_if(assets, [](const std::string& id) { return !CanCreateFrom(id); });
		if (assets.empty()) return false;
		const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(AssetPayload,
			ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
		if (!payload) return false;

		m_NextDropFault = CanAddAssets ? CheckMove(scene, {}, parent, before) : NoAssetsInGame;
		if (!m_NextDropFault.empty())
			ShowDropFault(m_NextDropFault);
		else if (payload->IsDelivery())
			m_Next = [this, assets, parent, before] { AddAssets(assets, parent, before); };  // The lines are still being drawn
		return true;
	}

	void HierarchyPanel::DescribeOptions(VizEngine::FieldFile& file)
	{
		file.AddGroup("Hierarchy", Options)
			.Choice("Order", &HierarchyOptions::Order, { "Scene", "Name", "Kind" }).Help("Only of the lines. Dropping between two of them works in the order of the scene")
			.Field("Icons", &HierarchyOptions::ShowIcons)
			.Field("Kind", &HierarchyOptions::ShowKind).Help("A column that says what the entity is")
			.Field("Number Below", &HierarchyOptions::ShowCount).Help("How many entities are in the branch")
			.Field("Guides", &HierarchyOptions::ShowGuides).Help("Lines from a parent down to its last child")
			.Field("Stripes", &HierarchyOptions::Stripes)
			.Field("Changes", &HierarchyOptions::ShowChanges).Help("A dot at each part of a prefab copy that is different from the prefab")
			.Field("Always Eyes and Locks", &HierarchyOptions::AlwaysMarks).Help("Otherwise only in the line below the mouse, and where something is hidden or locked")
			.Field("Row Height", &HierarchyOptions::RowHeight, { 1.0f, 2.5f })
			.Field("Parts of Prefabs", &HierarchyOptions::ShowParts)
			.Field("Switched Off", &HierarchyOptions::ShowDisabled)
			.Field("Made by Code", &HierarchyOptions::ShowTransient).Help("Entities that no scene file contains")
			.Field("Follow", &HierarchyOptions::Follow).Help("Open branches after a search or a drop, so that the selected entity is visible")
			.Field("Keep Place", &HierarchyOptions::KeepPlace).Help("A dropped entity stays where it is in the world. Otherwise its numbers stay, and it moves");
	}
}
