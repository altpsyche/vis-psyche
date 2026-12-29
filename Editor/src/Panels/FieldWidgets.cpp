// Editor/src/Panels/FieldWidgets.cpp

#include "FieldWidgets.h"
#include "AssetDrag.h"
#include "Core/ComponentEditing.h"
#include "HierarchyPanel.h"
#include "Icons.h"

#include <VizEngine/Core/Assets.h>
#include <VizEngine/Core/Components.h>
#include <VizEngine/Core/Paths.h>
#include <VizEngine/Core/Prefab.h>
#include <VizEngine/Engine.h>
#include <VizEngine/GUI/UIManager.h>

#include <imgui.h>
#include <imgui_internal.h>  // TempInputText(), ImGuiItemFlags_MixedValue

#include <algorithm>
#include <cstdio>
#include <filesystem>

namespace Editor
{
	static constexpr const char* s_Mixed = "-";

	// =========================================================================
	// From the start of a change to its end
	// =========================================================================

	void FieldWidgets::Begin(VizEngine::Scene& scene, const FieldOptions& options)
	{
		m_Scene = &scene;
		m_Options = &options;
		m_Picker.GetPicture = options.Pictures ? GetPicture : PictureSource();  // Chapter 72g
		// Here, because ImGui itself takes the number away from the mouse when somebody presses Escape
		if (m_ActiveID != 0 && !m_IsTyping && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
		{
			m_Change.Cancel(scene.GetRegistry());
			ImGui::ClearActiveID();
			Forget();
		}
		// A click on another entity changes what the panel shows, before the text field knows that it has lost the keyboard
		if (m_ActiveID != 0 && ImGui::GetActiveID() != m_ActiveID)
			EndChange();
	}

	void FieldWidgets::StartChange(unsigned int id, int index, bool isTyping)
	{
		EndChange();
		m_Change.Begin(m_Scene->GetRegistry(), *m_Entities, m_Place, index);
		m_ActiveID = id;
		m_IsTyping = isTyping;
		m_KeepsProportions = m_Options->KeepProportions && m_Place.Type->Name == "Transform" && m_Place.Field->Name == "Scale";
	}

	void FieldWidgets::EndChange()
	{
		// Escape has given back the old text
		if (m_ActiveID != 0 && m_IsTyping && m_Typed != m_TypedBefore)
		{
			if (const auto calculation = ReadCalculation(m_Typed))
				m_Change.Type(m_Scene->GetRegistry(), *calculation, m_KeepsProportions);
		}
		Forget();
	}

	void FieldWidgets::Forget()
	{
		m_Change.End();
		m_ActiveID = 0;
		m_IsTyping = false;
	}

	void FieldWidgets::SetAll(const StoredValue& value)
	{
		SetValue(m_Scene->GetRegistry(), *m_Entities, m_Place, value);
	}

	void FieldWidgets::Draw(const Entities& entities, const FieldPlace& place)
	{
		m_Entities = &entities;
		m_Place = place;
		m_IsMixed = !HasSameValue(m_Scene->GetRegistry(), entities, place);
		std::visit([this](auto* value) { DrawValue(value); }, place.Get(m_Scene->GetRegistry(), entities.front()));
	}

	// =========================================================================
	// Numbers
	// =========================================================================

	void FieldWidgets::DrawNumber(int index, float width)
	{
		entt::registry& registry = m_Scene->GetRegistry();
		const VizEngine::FieldValue value = m_Place.Get(registry, m_Entities->front());
		const VizEngine::FieldRange& range = m_Place.Field->Range;
		const bool isWhole = std::holds_alternative<int*>(value);
		const bool isMixed = !HasSameNumber(registry, *m_Entities, m_Place, index);
		double number = GetNumber(m_Place, value, index);

		ImGui::PushID(index);
		const char* label = "##Number";
		const ImGuiID id = ImGui::GetID(label);
		const ImVec2 place = ImGui::GetCursorScreenPos();
		ImRect box(place, ImVec2(place.x + width, place.y + ImGui::GetFrameHeight()));
		bool isVisible = true;
		if (m_ActiveID == id && m_IsTyping)
		{
			ImGui::ItemSize(box);
			isVisible = ImGui::ItemAdd(box, id, nullptr, ImGuiItemFlags_Inputable);
		}
		else
		{
			char format[8] = "%.0f";
			if (isMixed && m_ActiveID != id)  // While somebody drags it, the number of the main entity helps
				std::snprintf(format, sizeof(format), "%s", s_Mixed);
			else if (!isWhole)
				std::snprintf(format, sizeof(format), "%%.%df", std::clamp(m_Options->Digits, 0, 6));
			const double min = range.Min, max = range.Max;
			const bool isVector = std::holds_alternative<glm::vec3*>(value);
			ImGui::SetNextItemWidth(width);
			if (isVector && m_Options->ColorAxes)
			{
				static constexpr ImU32 colors[] = { IM_COL32(230, 70, 80, 255), IM_COL32(110, 190, 70, 255), IM_COL32(70, 130, 240, 255) };
				ImGui::SetNextItemColorMarker(colors[index]);
			}

			// We do the typing, because ImGui allows no = and no brackets. The flag lets the Tab key stop here
			ImGui::PushItemFlag(ImGuiItemFlags_Inputable, true);
			const ImGuiSliderFlags flags = ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp;
			const bool isMoved = range.Min < range.Max && !isVector
				? ImGui::SliderScalar(label, ImGuiDataType_Double, &number, &min, &max, format, flags)
				: ImGui::DragScalar(label, ImGuiDataType_Double, &number, isWhole ? 0.1f : range.Speed, range.Min < range.Max ? &min : nullptr,
					range.Min < range.Max ? &max : nullptr, format, flags);
			ImGui::PopItemFlag();

			const ImGuiContext& context = *ImGui::GetCurrentContext();
			const bool isClicked = ImGui::IsItemHovered() && (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)
				|| (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::GetIO().KeyCtrl));
			if (isClicked || (context.NavActivateId == id && (context.NavActivateFlags & ImGuiActivateFlags_PreferInput)))
			{
				StartChange(id, index, true);
				std::snprintf(m_Typed, sizeof(m_Typed), "%.7g", GetNumber(m_Place, value, index));
				if (isMixed)
					m_Typed[0] = '\0';
				m_TypedBefore = m_Typed;
			}
			else
			{
				if (ImGui::IsItemActivated())
					StartChange(id, index, false);
				if (isMoved)
					m_Change.Drag(registry, number, m_Options->ShiftTogether, m_KeepsProportions);
			}
		}
		if (isVisible && m_ActiveID == id && m_IsTyping)
			ImGui::TempInputText(box, id, label, m_Typed, sizeof(m_Typed));
		ImGui::PopID();
	}

	void FieldWidgets::DrawValue(float*) { DrawNumber(0, ImGui::CalcItemWidth()); }

	void FieldWidgets::DrawValue(int* value)
	{
		const std::vector<std::string>& choices = m_Place.Field->Choices;
		if (choices.empty())
		{
			DrawNumber(0, ImGui::CalcItemWidth());
			return;
		}

		const bool isKnown = *value >= 0 && *value < static_cast<int>(choices.size());
		if (!ImGui::BeginCombo("##Choice", m_IsMixed ? s_Mixed : isKnown ? choices[*value].c_str() : "?")) return;
		for (int i = 0; i < static_cast<int>(choices.size()); i++)
		{
			if (ImGui::Selectable(choices[i].c_str(), !m_IsMixed && i == *value)) SetAll(i);
		}
		ImGui::EndCombo();
	}

	void FieldWidgets::DrawValue(glm::vec3* value)
	{
		if (m_Place.Field->Color)
		{
			glm::vec3 color = *value;
			if (ImGui::ColorEdit3("##Color", &color.x)) SetAll(color);
			if (m_IsMixed)
				ImGui::SetItemTooltip("The entities have different colors. This is the one of the main entity");
			return;
		}
		const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
		const float width = std::max(1.0f, (ImGui::CalcItemWidth() - 2.0f * gap) / 3.0f);
		ImGui::BeginGroup();
		for (int i = 0; i < 3; i++)
		{
			if (i > 0)
				ImGui::SameLine(0.0f, gap);
			DrawNumber(i, width);
		}
		ImGui::EndGroup();
	}

	// Chapter 70c
	void FieldWidgets::DrawValue(glm::vec4* value)
	{
		glm::vec4 color = *value;
		if (ImGui::ColorEdit4("##Color", &color.x, ImGuiColorEditFlags_AlphaPreviewHalf)) SetAll(color);
		if (m_IsMixed)
			ImGui::SetItemTooltip("The entities have different colors. This is the one of the main entity");
	}

	void FieldWidgets::DrawValue(VizEngine::Material::AlphaMode* value)
	{
		const std::vector<std::string>& choices = m_Place.Field->Choices;
		if (!ImGui::BeginCombo("##Mode", m_IsMixed ? s_Mixed : choices[static_cast<int>(*value)].c_str())) return;
		for (int i = 0; i < static_cast<int>(choices.size()); i++)
		{
			const auto mode = static_cast<VizEngine::Material::AlphaMode>(i);
			if (ImGui::Selectable(choices[i].c_str(), !m_IsMixed && mode == *value)) SetAll(mode);
		}
		ImGui::EndCombo();
	}

	// =========================================================================
	// Switches and texts
	// =========================================================================

	void FieldWidgets::DrawValue(bool* value)
	{
		bool isOn = *value;
		ImGui::PushItemFlag(ImGuiItemFlags_MixedValue, m_IsMixed);
		if (ImGui::Checkbox("##Switch", &isOn)) SetAll(isOn);
		ImGui::PopItemFlag();
	}

	void FieldWidgets::DrawValue(std::string* value)
	{
		std::string text = m_IsMixed ? "" : *value;
		const ImVec2 place = ImGui::GetCursorScreenPos();
		if (VizEngine::Engine::Get().GetUIManager().InputText("##Text", text)) SetAll(text);
		if (m_IsMixed && !ImGui::IsItemActive())
		{
			const ImVec2 padding = ImGui::GetStyle().FramePadding;
			ImGui::GetWindowDrawList()->AddText(ImVec2(place.x + padding.x, place.y + padding.y), ImGui::GetColorU32(ImGuiCol_Text), s_Mixed);
		}
	}

	// All messages that have a name (Chapter 66b)
	void FieldWidgets::DrawValue(VizEngine::MessageName* value)
	{
		const auto& types = VizEngine::Messages::GetAll();
		const bool isKnown = value->Value.empty() || std::any_of(types.begin(), types.end(), [&](const auto& type) { return type.Name == value->Value; });
		const std::string name = value->Value.empty() ? "None" : value->Value + (isKnown ? "" : " (unknown)");
		if (!ImGui::BeginCombo("##Message", m_IsMixed ? s_Mixed : name.c_str())) return;
		if (ImGui::Selectable("None")) SetAll(VizEngine::MessageName());
		for (const auto& type : types)
		{
			if (ImGui::Selectable(type.Name.c_str(), !m_IsMixed && type.Name == value->Value)) SetAll(VizEngine::MessageName{ type.Name });
		}
		ImGui::EndCombo();
	}

	// =========================================================================
	// Entities and assets
	// =========================================================================

	void FieldWidgets::DrawValue(entt::entity* value)
	{
		const entt::registry& registry = m_Scene->GetRegistry();
		const bool isValid = registry.valid(*value);
		std::string preview = "None";
		if (m_IsMixed)
			preview = s_Mixed;
		else if (isValid)
			preview = std::string(GetIcon(*m_Scene, *value)) + "  " + GetName(*m_Scene, *value);
		else if (const auto* kept = registry.try_get<VizEngine::KeptReferences>(m_Entities->front()); kept && kept->IDs.contains(VizEngine::KeptReferences::GetKey(m_Place.Type->Name, m_Place.Field->Name, m_Place.Element)))
			preview = "Missing";  // Chapter 69d

		const bool canShow = isValid && !m_IsMixed;
		const float button = ImGui::GetFrameHeight();
		const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
		ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - (canShow ? button + gap : 0.0f));
		const bool isChosen = m_Picker.Draw("##Entity", preview, [this]
		{
			std::vector<PickerItem> items = { { "None" } };
			for (auto [entity, name] : m_Scene->GetRegistry().view<VizEngine::Name>().each())
				items.push_back({ name.Value, "", GetIcon(*m_Scene, entity), entity });
			std::stable_sort(items.begin() + 1, items.end(), [](const PickerItem& a, const PickerItem& b) { return a.Name < b.Name; });
			return items;
		});
		if (isChosen && (m_Picker.GetChosen().Entity == entt::null || registry.valid(m_Picker.GetChosen().Entity)))
			SetAll(m_Picker.GetChosen().Entity);

		// A line of the hierarchy
		if (ImGui::BeginDragDropTarget())
		{
			const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(EntityPayload);
			if (payload && payload->DataSize == sizeof(entt::entity))
			{
				const entt::entity dropped = *static_cast<const entt::entity*>(payload->Data);
				if (registry.valid(dropped)) SetAll(dropped);
			}
			ImGui::EndDragDropTarget();
		}
		if (!canShow) return;
		ImGui::SameLine(0.0f, gap);
		if (ImGui::Button(Icons::Target, ImVec2(button, 0.0f)))
			Show(*value);
		ImGui::SetItemTooltip("Select it");
	}

	// The end of an ID says more than the beginning
	static PickerItem ToItem(const std::string& id)
	{
		const size_t slash = id.rfind('/', id.find('#'));
		const size_t name = id.starts_with("builtin/") || slash == std::string::npos ? 0 : slash + 1;
		PickerItem item{ id.substr(name), id.substr(0, name) };
		item.Asset = id;  // Chapter 72g
		return item;
	}

	// Files of one set often differ only at the end, such as brick_diff.jpg and brick_rough.jpg (Chapter 70c)
	std::string FitEnd(const std::string& text, float width)
	{
		if (ImGui::CalcTextSize(text.c_str()).x <= width) return text;
		size_t start = 0;
		do
		{
			start++;
			while (start < text.size() && (static_cast<unsigned char>(text[start]) & 0xC0) == 0x80) start++;  // Not inside of a letter
		} while (start < text.size() && ImGui::CalcTextSize(("..." + text.substr(start)).c_str()).x > width);
		return "..." + text.substr(start);
	}

	// The entities that somebody drops on the last item. A line of the hierarchy stands for one or several (Chapter 70d)
	static std::vector<entt::entity> TakeDropped(const entt::registry& registry)
	{
		std::vector<entt::entity> entities;
		if (!ImGui::BeginDragDropTarget()) return entities;
		if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(EntityPayload))
		{
			const auto* first = static_cast<const entt::entity*>(payload->Data);
			entities.assign(first, first + payload->DataSize / sizeof(entt::entity));
			std::erase_if(entities, [&](entt::entity entity) { return !registry.valid(entity); });
		}
		ImGui::EndDragDropTarget();
		return entities;
	}

	// The files of those that are copies of a prefab (Chapter 70d)
	static std::vector<std::shared_ptr<const VizEngine::Prefab>> FindPrefabs(const VizEngine::Scene& scene, const std::vector<entt::entity>& entities)
	{
		std::vector<std::shared_ptr<const VizEngine::Prefab>> prefabs;
		for (entt::entity entity : entities)
			if (scene.GetRegistry().all_of<VizEngine::PrefabCopy>(entity)) prefabs.push_back(VizEngine::Assets::GetPrefab(VizEngine::GetPrefabPath(scene, entity)));
		return prefabs;
	}

	// ----- Assets for fields (Chapter 72) -----

	template <typename Value> constexpr AssetKind KindOf = AssetKind::Other;  // A field that takes no asset
	template <> constexpr AssetKind KindOf<std::shared_ptr<VizEngine::Mesh>> = AssetKind::Mesh;
	template <> constexpr AssetKind KindOf<std::shared_ptr<VizEngine::Material>> = AssetKind::Material;
	template <> constexpr AssetKind KindOf<std::shared_ptr<VizEngine::Texture>> = AssetKind::Texture;
	template <> constexpr AssetKind KindOf<std::shared_ptr<VizEngine::Sky>> = AssetKind::Sky;
	template <> constexpr AssetKind KindOf<std::shared_ptr<const VizEngine::Prefab>> = AssetKind::Prefab;
	template <> constexpr AssetKind KindOf<VizEngine::SceneLink> = AssetKind::Scene;

	// nullptr after a typing error or for a broken file. Then the old value stays, and the console says why
	template <typename Asset>
	static std::shared_ptr<Asset> LoadAsset(const std::string& id, VizEngine::TextureUse use)
	{
		using VizEngine::Assets;
		if constexpr (std::is_same_v<Asset, VizEngine::Mesh>)
		{
			const auto mesh = Assets::GetMesh(id);
			return mesh->IsMissing() ? nullptr : mesh;
		}
		else if constexpr (std::is_same_v<Asset, const VizEngine::Prefab>)
		{
			const auto prefab = Assets::GetPrefab(id);
			return VizEngine::IsPrefabMissing(prefab) ? nullptr : prefab;
		}
		else if constexpr (std::is_same_v<Asset, VizEngine::Material>)
			return Assets::GetMaterial(id);
		else if constexpr (std::is_same_v<Asset, VizEngine::Texture>)
			return Assets::GetTexture(id, use);
		else
			return Assets::GetSky(id);
	}

	// In front of the field, which gets the rest of the width (Chapter 72g)
	void FieldWidgets::DrawPicture(const std::string& id, AssetKind kind)
	{
		const float size = ImGui::GetFrameHeight(), gap = ImGui::GetStyle().ItemInnerSpacing.x;
		const float width = ImGui::CalcItemWidth() - size - gap;
		const VizEngine::Texture* picture = id.empty() || !GetPicture ? nullptr : GetPicture(id);
		DrawAsset(picture, kind, size);
		if (picture && ImGui::BeginItemTooltip())
		{
			DrawLargePicture(*picture, 16.0f * ImGui::GetFontSize());
			ImGui::EndTooltip();
		}
		ImGui::SameLine(0.0f, gap);
		ImGui::SetNextItemWidth(width);
	}

	template <typename Asset>
	void FieldWidgets::DrawValue(std::shared_ptr<Asset>* value)
	{
		constexpr bool isPrefab = std::is_same_v<Asset, const VizEngine::Prefab>;
		constexpr bool isMaterial = std::is_same_v<Asset, VizEngine::Material>;
		constexpr bool isTexture = std::is_same_v<Asset, VizEngine::Texture>;
		const std::string id = *value ? VizEngine::Assets::FindID(*value) : "";
		std::string preview = id.empty() ? (*value ? "In the scene" : "None") : ToItem(id).Name;
		if constexpr (isMaterial)
			if (*value && id.empty() && !(*value)->Name.empty()) preview = (*value)->Name;  // It can be in a prefab too (Chapter 70c)
		if constexpr (isPrefab)
			if (VizEngine::IsPrefabMissing(*value)) preview += " (missing)";  // Chapter 70d
		if (m_IsMixed)
			preview = s_Mixed;

		if (!isTexture && m_Options->Pictures)
			DrawPicture(m_IsMixed ? "" : id, KindOf<std::shared_ptr<Asset>>);  // Chapter 72g
		if constexpr (isTexture)  // Chapter 70c
		{
			const float size = ImGui::GetFrameHeight(), gap = ImGui::GetStyle().ItemInnerSpacing.x;
			const float width = ImGui::CalcItemWidth() - size - gap;
			if (*value && !m_IsMixed)
			{
				const auto picture = static_cast<ImTextureID>((*value)->GetPictureID());
				ImGui::Image(picture, ImVec2(size, size));
				if (ImGui::BeginItemTooltip())
				{
					const float side = 16.0f * ImGui::GetFontSize();
					const float scale = side / static_cast<float>(std::max({ (*value)->GetWidth(), (*value)->GetHeight(), 1 }));
					ImGui::Image(picture, ImVec2(scale * static_cast<float>((*value)->GetWidth()), scale * static_cast<float>((*value)->GetHeight())));
					ImGui::Text("%d x %d", (*value)->GetWidth(), (*value)->GetHeight());
					ImGui::EndTooltip();
				}
			}
			else
				ImGui::Dummy(ImVec2(size, size));
			ImGui::SameLine(0.0f, gap);
			ImGui::SetNextItemWidth(width);
		}

		preview = FitEnd(preview, ImGui::CalcItemWidth() - ImGui::GetFrameHeight() - 2.0f * ImGui::GetStyle().FramePadding.x);
		const bool isChosen = m_Picker.Draw("##Asset", preview, [this, value]
		{
			std::vector<PickerItem> items;
			if (!isMaterial) items.push_back({ "None" });  // Each surface needs a material
			for (const std::string& asset : ListAssets(value, m_Place.Field->Use)) items.push_back(ToItem(asset));
			return items;
		}, true);
		if (!id.empty() && !m_IsMixed)
			ImGui::SetItemTooltip("%s", id.c_str());
		if constexpr (isPrefab)  // Chapter 70d
		{
			if (const auto dropped = FindPrefabs(*m_Scene, TakeDropped(m_Scene->GetRegistry())); !dropped.empty()) SetAll(dropped.front());
		}
		if (const auto dropped = TakeAssets(KindOf<std::shared_ptr<Asset>>); !dropped.empty())  // Chapter 72
		{
			if (const auto asset = LoadAsset<Asset>(dropped.front(), m_Place.Field->Use)) SetAll(asset);
		}
		if (!isChosen) return;

		const std::string name = m_Picker.GetChosen().Folder + m_Picker.GetChosen().Name;
		if (name == "None" && !isMaterial)
			SetAll(std::shared_ptr<Asset>());
		else if (const auto asset = LoadAsset<Asset>(name, m_Place.Field->Use))
			SetAll(asset);
	}

	// Chapter 70d
	void FieldWidgets::DrawValue(VizEngine::SceneLink* value)
	{
		std::string preview = value->Path.empty() ? "None" : ToItem(value->Path).Name;
		if (!value->Path.empty() && !std::filesystem::exists(VizEngine::Paths::Resolve(value->Path))) preview += " (missing)";
		if (m_IsMixed) preview = s_Mixed;
		if (m_Options->Pictures)
			DrawPicture(m_IsMixed ? "" : value->Path, AssetKind::Scene);  // Chapter 72g
		preview = FitEnd(preview, ImGui::CalcItemWidth() - ImGui::GetFrameHeight() - 2.0f * ImGui::GetStyle().FramePadding.x);
		const bool isChosen = m_Picker.Draw("##Scene", preview, [value]
		{
			std::vector<PickerItem> items = { { "None" } };
			for (const std::string& scene : ListAssets(value)) items.push_back(ToItem(scene));
			return items;
		});
		if (!value->Path.empty() && !m_IsMixed) ImGui::SetItemTooltip("%s", value->Path.c_str());
		if (const auto dropped = TakeAssets(AssetKind::Scene); !dropped.empty()) SetAll(VizEngine::SceneLink{ dropped.front() });  // Chapter 72
		if (!isChosen) return;
		const std::string path = m_Picker.GetChosen().Folder + m_Picker.GetChosen().Name;
		SetAll(VizEngine::SceneLink{ path == "None" ? "" : path });
	}

	// The panel draws the elements, each one with a line of its own
	template <typename Element>
	void FieldWidgets::DrawValue(std::vector<Element>* list)
	{
		entt::registry& registry = m_Scene->GetRegistry();
		const int count = static_cast<int>(list->size());
		const bool isSameCount = HasSameCount(registry, *m_Entities, m_Place);
		const std::string text = !isSameCount ? "Different" : count == 0 ? "Empty" : std::to_string(count) + (count == 1 ? " element" : " elements");
		const char* label = isSameCount ? Icons::Add : "Make Equal";
		const float button = isSameCount ? ImGui::GetFrameHeight() : ImGui::CalcTextSize(label).x + 2.0f * ImGui::GetStyle().FramePadding.x;
		const float right = ImGui::GetCursorPosX() + ImGui::CalcItemWidth() - button;

		std::vector<int> order = MakeOrder(count);
		ImGui::BeginGroup();
		ImGui::AlignTextToFramePadding();
		ImGui::TextDisabled("%s", text.c_str());
		ImGui::SameLine();
		ImGui::SetCursorPosX(right);
		const bool isPressed = ImGui::Button(label, ImVec2(button, 0.0f));
		ImGui::SetItemTooltip("%s", isSameCount ? "Add an element" : "The lists have different lengths. All of them get the one of the main entity");
		ImGui::EndGroup();

		// Something that is dropped here comes at the end of the list
		std::vector<Element> added;
		if constexpr (std::is_same_v<Element, entt::entity>)
			added = TakeDropped(registry);
		else if constexpr (std::is_same_v<Element, std::shared_ptr<const VizEngine::Prefab>>)
			added = FindPrefabs(*m_Scene, TakeDropped(registry));
		// Chapter 72
		if constexpr (KindOf<Element> == AssetKind::Scene)
		{
			for (const std::string& path : TakeAssets(KindOf<Element>)) added.push_back({ path });
		}
		else if constexpr (KindOf<Element> != AssetKind::Other)
		{
			for (const std::string& asset : TakeAssets(KindOf<Element>))
				if (const auto loaded = LoadAsset<typename Element::element_type>(asset, m_Place.Field->Use)) added.push_back(loaded);
		}

		if (isPressed && !isSameCount)
			SetAll(std::vector<Element>(*list));
		else if (isSameCount && (isPressed || !added.empty()))
		{
			order.insert(order.end(), isPressed ? 1 : added.size(), -1);
			Arrange(registry, *m_Entities, m_Place, order);  // From here on, "list" has other elements
			for (size_t i = 0; i < added.size() && !isPressed; i++)
			{
				FieldPlace place = m_Place;
				place.Element = count + static_cast<int>(i);
				SetValue(registry, *m_Entities, place, added[i]);
			}
		}
	}
}
