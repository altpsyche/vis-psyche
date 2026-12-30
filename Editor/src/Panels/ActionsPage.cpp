// Editor/src/Panels/ActionsPage.cpp

#include "ActionsPage.h"
#include "Core/AssetList.h"
#include "Icons.h"

#include <VizEngine/Core/Input.h>
#include <VizEngine/Core/Paths.h>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <spdlog/fmt/fmt.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <utility>

namespace Editor
{
	using VizEngine::ActionEntry;
	using VizEngine::ActionType;
	using VizEngine::BindingEntry;
	using VizEngine::InputDevice;
	using VizEngine::Paths;

	static constexpr const char* s_Types[] = { "button", "axis", "vector", "motion" };  // As in the file
	static constexpr const char* s_TypeLabels[] = { "Button", "Axis", "Vector", "Motion" };
	static constexpr float s_UsualSpeed = 600.0f;

	static ImVec4 ToColor(const glm::vec3& color) { return ImVec4(color.r, color.g, color.b, 1.0f); }

	static std::filesystem::path GetFile() { return Paths::Resolve("assets/input.json"); }

	ActionsPage::ActionsPage(TextHistory& history)
		: m_Document(GetFile(), history)
	{
		std::ifstream stream(Paths::Resolve("resources/editor/actions.json"));
		VizEngine::ReadInputFile(std::string(std::istreambuf_iterator<char>(stream), {}), m_Usual);
	}

	void ActionsPage::Read()
	{
		m_Waiting.reset();
		m_Typed.reset();
		m_Document.Read();
	}

	std::string ActionsPage::Update(bool isVisible)
	{
		if (!isVisible)
		{
			m_Waiting.reset();
			m_Typed.reset();
			m_IsTesting = false;
		}
		std::string fault;
		if (!m_Waiting && !ImGui::IsAnyItemActive()) fault = m_Document.Save();

		if (ImGui::GetTime() >= m_NextLook)
		{
			m_NextLook = ImGui::GetTime() + 0.5;
			if (!m_Waiting && !m_Document.IsChanged()) m_Document.Update();
			if (m_IsTesting) m_Test.ReloadChanged();
		}
		return fault;
	}

	void ActionsPage::Draw(const Theme& theme)
	{
		m_Theme = &theme;
		ImGui::SeparatorText("Actions");
		if (m_Document.IsBroken())
		{
			ImGui::TextColored(ToColor(theme.Error), "assets/input.json is not a valid JSON object.");
			ImGui::TextUnformatted("Correct it by hand, and the actions come back.");
			if (ImGui::Button("Open the File")) OpenCode(Paths::ToUtf8(GetFile().lexically_relative(Paths::GetProjectFile().parent_path())), 0);
			return;
		}

		m_Code.Update(ImGui::GetTime());
		m_Users = FindControlUsers(m_Document.Actions);
		if (m_Waiting) ReadControl();
		m_IsOnField = false;
		DrawTools();

		ImGuiTextFilter filter(m_Search);
		for (size_t i = 0; i < m_Document.Actions.size(); i++)
		{
			std::string words = m_Document.Actions[i].Name;
			for (const BindingEntry& binding : m_Document.Actions[i].Bindings)
				for (const auto& [part, control] : binding.Controls) words += " " + control;
			if (i != m_New && !filter.PassFilter(words.c_str())) continue;
			ImGui::PushID(static_cast<int>(i));
			DrawAction(i);
			ImGui::PopID();
		}
		if (m_Removed)
		{
			m_Document.Actions.erase(m_Document.Actions.begin() + static_cast<std::ptrdiff_t>(*m_Removed));
			m_Removed.reset();
			m_Typed.reset();
		}
		if (m_Document.Actions.empty()) ImGui::TextDisabled("This project has no actions yet.");
		DrawUnknown();
		// A button of ImGui is pressed when the mouse lets go of it. That is too late for a click which was the answer
		if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) m_IgnoresClick = false;
	}

	void ActionsPage::DrawTools()
	{
		const float unit = ImGui::GetFontSize();
		const auto add = [this](ActionEntry action)
		{
			std::string name = action.Name;
			for (int i = 2; !CheckActionName(m_Document.Actions, m_Document.Actions.size(), action.Name).empty(); i++)
				action.Name = name + " " + std::to_string(i);
			m_Document.Actions.push_back(std::move(action));
			m_Search[0] = '\0';
		};

		if (ImGui::Button((std::string(Icons::Add) + " Action").c_str()))
		{
			add({ "New Action", s_Types[0], {}, {} });
			m_New = m_Document.Actions.size() - 1;
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth(9.0f * unit);
		if (ImGui::BeginCombo("##Usual", "Usual actions"))
		{
			for (const ActionEntry& action : m_Usual)
			{
				const bool isThere = !CheckActionName(m_Document.Actions, m_Document.Actions.size(), action.Name).empty();
				if (ImGui::Selectable(action.Name.c_str(), isThere, isThere ? ImGuiSelectableFlags_Disabled : ImGuiSelectableFlags_None)) add(action);
			}
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip("Actions that most games have, with keys and gamepad");

		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(m_IsTesting ? ImGuiCol_ButtonActive : ImGuiCol_Button));
		if (ImGui::Button((std::string(Icons::Play) + " Test").c_str()))
		{
			m_IsTesting = !m_IsTesting;
			if (m_IsTesting) m_Test.Load(GetFile());
		}
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip("Press keys, and see what the game would get. Until you switch it off, keys are no commands of the editor");

		ImGui::SameLine();
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint("##Search", "Search action or key", m_Search, sizeof(m_Search), ImGuiInputTextFlags_EscapeClearsAll);
		ImGui::Spacing();

		if (!m_IsTesting) return;
		VizEngine::InputFrame frame;
		frame.UnscaledDelta = ImGui::GetIO().DeltaTime;
		frame.Read = [](VizEngine::InputControl control)
		{
			// The game gets the mouse only while it has the cursor, but here the cursor is free
			if (control.Device == InputDevice::MouseMove) return VizEngine::Input::GetMouseDelta() * glm::vec2(1.0f, -1.0f);
			return VizEngine::InputActions::ReadDevice(control);
		};
		m_Test.Update(frame);
	}

	// =========================================================================
	// One action
	// =========================================================================
	void ActionsPage::DrawAction(size_t index)
	{
		ActionEntry& action = m_Document.Actions[index];
		const float unit = ImGui::GetFontSize(), gap = ImGui::GetStyle().ItemInnerSpacing.x;

		ImGui::SetNextItemOpen(true, ImGuiCond_FirstUseEver);
		const bool isOpen = ImGui::TreeNodeEx("##Open", ImGuiTreeNodeFlags_FramePadding | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_AllowOverlap);
		ImGui::SameLine(1.8f * unit);
		DrawName(index);

		ImGui::SameLine(0.0f, gap);
		ImGui::SetNextItemWidth(6.0f * unit);
		const auto type = VizEngine::FindActionType(action.Type);
		if (ImGui::BeginCombo("##Type", type ? s_TypeLabels[static_cast<int>(*type)] : action.Type.c_str()))
		{
			for (int i = 0; i < 4; i++)
				if (ImGui::Selectable(s_TypeLabels[i], action.Type == s_Types[i])) action.Type = s_Types[i];
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip("Button: pressed or not. Axis: from -1 to 1. Vector: two axes. Motion: how far something moves");

		// 0.2 for sticks and 0.5 for buttons, without an entry in the file
		ImGui::SameLine(0.0f, gap);
		ImGui::SetNextItemWidth(5.0f * unit);
		const float usual = type == ActionType::Button ? 0.5f : VizEngine::Input::DeadZone;
		float zone = action.DeadZone.value_or(usual);
		if (ImGui::SliderFloat("##Zone", &zone, 0.0f, 0.95f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) action.DeadZone = zone;
		if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) action.DeadZone.reset();
		ImGui::SetItemTooltip("%s Right click: the usual value", type == ActionType::Button ? "How far a trigger has to be pulled." : "Dead zone: a stick that is closer to its middle counts as 0.");

		ImGui::SameLine(0.0f, gap);
		if (ImGui::Button(Icons::Add)) ImGui::OpenPopup("Add");
		ImGui::SetItemTooltip("Another way to do this");
		if (ImGui::BeginPopup("Add"))
		{
			if (ImGui::MenuItem("One Control")) AddBinding(index, { "control" });
			if (type == ActionType::Axis && ImGui::MenuItem("Two Directions")) AddBinding(index, { "negative", "positive" });
			if ((type == ActionType::Vector || type == ActionType::Motion) && ImGui::MenuItem("Four Directions")) AddBinding(index, { "up", "down", "left", "right" });
			ImGui::EndPopup();
		}
		ImGui::SameLine(0.0f, gap);
		if (ImGui::Button(Icons::Remove)) m_Removed = index;
		ImGui::SetItemTooltip("Remove the action");
		if (m_IsTesting) DrawTest(action);

		// Before the name changes (the editor does not write into the code)
		const auto code = m_Code.Get().find(action.Name);
		if (m_Typed == index && code != m_Code.Get().end() && m_Name != action.Name)
		{
			ImGui::Indent(1.8f * unit);
			ImGui::TextColored(ToColor(m_Theme->Warning), "The code asks for \"%s\". You have to change it there:", action.Name.c_str());
			DrawLines(action.Name);
			ImGui::Unindent(1.8f * unit);
		}
		if (m_Typed == index && !m_Fault.empty()) ImGui::TextColored(ToColor(m_Theme->Error), "%s", m_Fault.c_str());

		if (!isOpen) return;
		ImGui::Indent(1.8f * unit);
		std::optional<size_t> removed;
		for (size_t i = 0; i < action.Bindings.size(); i++)
		{
			ImGui::PushID(static_cast<int>(i));
			DrawBinding(index, i);
			ImGui::SameLine(0.0f, gap);
			if (ImGui::Button(Icons::Remove)) removed = i;
			ImGui::PopID();
		}
		if (removed)
		{
			m_Waiting.reset();
			action.Bindings.erase(action.Bindings.begin() + static_cast<std::ptrdiff_t>(*removed));
		}
		if (action.Bindings.empty()) ImGui::TextDisabled("No controls yet");
		if (code != m_Code.Get().end())
		{
			const bool fits = std::all_of(code->second.begin(), code->second.end(), [&](const ActionUse& use) { return FitsType(use.Type, action.Type); });
			if (!fits) ImGui::TextColored(ToColor(m_Theme->Warning), "The code asks for another type:");
			if (!fits) DrawLines(action.Name);
		}
		ImGui::Unindent(1.8f * unit);
		ImGui::Spacing();
	}

	void ActionsPage::DrawName(size_t index)
	{
		ActionEntry& action = m_Document.Actions[index];
		std::string name = m_Typed == index ? m_Name : action.Name;
		ImGui::SetNextItemWidth(11.0f * ImGui::GetFontSize());
		if (m_New == index)
		{
			ImGui::SetKeyboardFocusHere();
			ImGui::SetScrollHereY();
			m_New.reset();
		}
		ImGui::InputText("##Name", &name, ImGuiInputTextFlags_AutoSelectAll);
		if (ImGui::IsItemActive())
		{
			m_Typed = index;
			m_Name = name;
			m_Fault = CheckActionName(m_Document.Actions, index, name);
		}
		else if (m_Typed == index)
		{
			if (m_Fault.empty()) action.Name = m_Name;
			m_Typed.reset();
		}
	}

	void ActionsPage::DrawLines(const std::string& name)
	{
		const auto uses = m_Code.Get().find(name);
		if (uses == m_Code.Get().end()) return;
		for (size_t i = 0; i < uses->second.size(); i++)
		{
			const CodeLine& line = uses->second[i].Line;
			ImGui::PushID(static_cast<int>(i));
			if (ImGui::TextLink((line.File + ":" + std::to_string(line.Line)).c_str())) OpenCode(line.File, line.Line);
			ImGui::PopID();
		}
	}

	// The other direction: the code asks, and no action answers
	void ActionsPage::DrawUnknown()
	{
		bool hasTitle = false;
		for (const auto& [name, uses] : m_Code.Get())
		{
			if (!CheckActionName(m_Document.Actions, m_Document.Actions.size(), name).empty()) continue;
			if (!hasTitle)
			{
				ImGui::Spacing();
				ImGui::SeparatorText("Only in the Code");
			}
			hasTitle = true;
			ImGui::PushID(name.c_str());
			if (ImGui::Button("Add"))
				m_Document.Actions.push_back({ name, s_Types[static_cast<int>(uses.front().Type)], {}, {} });
			ImGui::SameLine();
			ImGui::TextColored(ToColor(m_Theme->Warning), "%s", name.c_str());
			ImGui::Indent(3.0f * ImGui::GetFontSize());
			DrawLines(name);
			ImGui::Unindent(3.0f * ImGui::GetFontSize());
			ImGui::PopID();
		}
	}

	void ActionsPage::DrawTest(const ActionEntry& entry)
	{
		const auto found = m_Test.GetAll().find(entry.Name);
		if (found == m_Test.GetAll().end()) return;
		const VizEngine::InputAction& action = found->second;
		const glm::vec2 value = action.Frame.Value;
		const float width = 7.0f * ImGui::GetFontSize(), height = ImGui::GetFrameHeight();

		ImGui::SameLine();
		const ImVec2 corner = ImGui::GetCursorScreenPos();
		ImGui::Dummy(ImVec2(width, height));
		ImDrawList* list = ImGui::GetWindowDrawList();
		const ImU32 color = ImGui::ColorConvertFloat4ToU32(ToColor(m_Theme->Playing));
		list->AddRectFilled(corner, ImVec2(corner.x + width, corner.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg), ImGui::GetStyle().FrameRounding);

		// A button fills it, an axis grows from the middle, and the others are numbers
		std::string text;
		if (action.Type == ActionType::Button)
		{
			if (action.Frame.Held) list->AddRectFilled(corner, ImVec2(corner.x + width, corner.y + height), color, ImGui::GetStyle().FrameRounding);
			text = action.Frame.Held ? "Held" : "";
		}
		else if (action.Type == ActionType::Axis)
		{
			const float middle = corner.x + 0.5f * width, end = middle + 0.5f * width * value.x;
			list->AddRectFilled(ImVec2(std::min(middle, end), corner.y), ImVec2(std::max(middle, end), corner.y + height), color);
			text = fmt::format("{:.2f}", value.x);
		}
		else
			text = fmt::format("{:.2f}, {:.2f}", value.x, value.y);
		const ImVec2 size = ImGui::CalcTextSize(text.c_str());
		list->AddText(ImVec2(corner.x + 0.5f * (width - size.x), corner.y + 0.5f * (height - size.y)), ImGui::GetColorU32(ImGuiCol_Text), text.c_str());
	}

	// =========================================================================
	// Bindings
	// =========================================================================
	void ActionsPage::AddBinding(size_t action, const std::vector<std::string>& parts)
	{
		BindingEntry binding;
		for (const std::string& part : parts) binding.Controls.push_back({ part, "" });
		std::vector<BindingEntry>& bindings = m_Document.Actions[action].Bindings;
		bindings.push_back(std::move(binding));
		Wait({ action, bindings.size() - 1, 0 });
	}

	void ActionsPage::DrawBinding(size_t action, size_t index)
	{
		BindingEntry& binding = m_Document.Actions[action].Bindings[index];
		const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
		bool needsSpeed = binding.Speed != 0.0f;
		for (size_t i = 0; i < binding.Controls.size(); i++)
		{
			const auto& [part, name] = binding.Controls[i];
			const auto control = VizEngine::GetControls().find(name);
			const bool isMouse = control != VizEngine::GetControls().end() && (control->second.Device == InputDevice::MouseMove || control->second.Device == InputDevice::MouseWheel);
			needsSpeed |= m_Document.Actions[action].Type == s_Types[3] && !name.empty() && !isMouse;

			ImGui::PushID(static_cast<int>(i));
			if (i > 0) ImGui::SameLine();
			if (part != "control")
			{
				std::string label = part;
				label[0] = static_cast<char>(label[0] - 'a' + 'A');
				ImGui::AlignTextToFramePadding();
				ImGui::TextDisabled("%s", label.c_str());
				ImGui::SameLine(0.0f, gap);
			}
			DrawControl({ action, index, i });
			ImGui::PopID();
		}
		if (!needsSpeed) return;
		ImGui::SameLine();
		ImGui::SetNextItemWidth(5.0f * ImGui::GetFontSize());
		ImGui::DragFloat("##Speed", &binding.Speed, 5.0f, 0.0f, 10000.0f, "%.0f /s");
		ImGui::SetItemTooltip("How far it moves in one second. The mouse moves about 600 in an easy turn");
	}

	void ActionsPage::DrawControl(const Place& place)
	{
		const ActionEntry& action = m_Document.Actions[place.Action];
		const std::string name = GetControl(place);
		const bool isWaiting = m_Waiting == place;

		// What is wrong with it, or who else has it
		std::string note, fault;
		const auto control = VizEngine::GetControls().find(name);
		if (!name.empty())
		{
			const auto type = VizEngine::FindActionType(action.Type);
			if (control == VizEngine::GetControls().end()) fault = "There is no control with this name";
			else if (type) fault = VizEngine::CheckControl(*type, action.Bindings[place.Binding].Controls[place.Part].first, control->second, action.Bindings[place.Binding].Speed);
			if (!fault.empty() && control != VizEngine::GetControls().end()) fault = name + " " + fault;
			for (const std::string& other : m_Users[name])
				if (other != action.Name) note += (note.empty() ? "Also in " : ", ") + other;
		}
		std::string label = isWaiting ? "Press it..." : name.empty() ? "None" : name;
		if (!isWaiting && control != VizEngine::GetControls().end() && control->second.Device == InputDevice::Key)
		{
			// The names mean places on an American keyboard
			const std::string printed = name.size() == 1 ? VizEngine::Input::GetKeyLabel(static_cast<VizEngine::KeyCode>(control->second.Code)) : "";
			if (!printed.empty() && printed != name) label = printed + " (" + name + ")";
		}

		const float width = (action.Bindings[place.Binding].Controls.size() > 1 ? 5.0f : 9.0f) * ImGui::GetFontSize();
		const bool hasColor = !isWaiting && (!fault.empty() || !note.empty());
		if (hasColor) ImGui::PushStyleColor(ImGuiCol_Text, ToColor(fault.empty() ? m_Theme->Warning : m_Theme->Error));
		if (isWaiting) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
		// All behind ### is the ID, which stays the same with another text
		if (ImGui::Button((label + "###Control").c_str(), ImVec2(std::max(width, ImGui::CalcTextSize(label.c_str()).x + 2.0f * ImGui::GetStyle().FramePadding.x), 0.0f)) && !isWaiting && !m_IgnoresClick)
			Wait(place);
		if (hasColor || isWaiting) ImGui::PopStyleColor();
		if (isWaiting) m_IsOnField = ImGui::IsItemHovered();
		const std::string help = !fault.empty() ? fault : !note.empty() ? note : "Click, then press a key, a mouse button or something on the gamepad";
		if (!isWaiting) ImGui::SetItemTooltip("%s", help.c_str());

		ImGui::SameLine(0.0f, 0.0f);
		ImGui::SetNextItemWidth(ImGui::GetFrameHeight());
		const bool isChosen = m_Picker.Draw("##List", "", []
		{
			std::vector<PickerItem> items;
			for (const auto& [each, device] : VizEngine::GetControls())
			{
				const bool isKey = device.Device == InputDevice::Key;
				const bool isMouse = device.Device == InputDevice::MouseButton || device.Device == InputDevice::MouseMove || device.Device == InputDevice::MouseWheel;
				items.push_back({ each, isKey ? "Keyboard" : isMouse ? "Mouse" : "Gamepad" });
			}
			std::stable_sort(items.begin(), items.end(), [](const PickerItem& a, const PickerItem& b) { return a.Folder > b.Folder; });
			return items;
		});
		if (isChosen) SetControl(place, m_Picker.GetChosen().Name);
	}

	// =========================================================================
	// Waiting for a control
	// =========================================================================

	// How far a stick or a trigger has to be moved, so that nobody chooses it by accident
	static bool IsUsed(const VizEngine::InputControl& control)
	{
		return control.Device != InputDevice::MouseMove && glm::length(VizEngine::InputActions::ReadDevice(control)) > 0.6f;
	}

	void ActionsPage::Wait(const Place& place)
	{
		m_Waiting = place;
		m_Held.clear();
		for (const auto& [name, control] : VizEngine::GetControls())
			if (IsUsed(control)) m_Held.insert(name);
	}

	void ActionsPage::ReadControl()
	{
		// The left button chooses itself only on the field. Everywhere else, it ends the waiting
		if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !m_IsOnField)
		{
			m_Waiting.reset();
			return;
		}
		for (const auto& [name, control] : VizEngine::GetControls())
		{
			if (!IsUsed(control)) m_Held.erase(name);
			else if (!m_Held.contains(name))
			{
				m_IgnoresClick = true;
				return SetControl(*m_Waiting, name);
			}
		}
	}

	void ActionsPage::SetControl(const Place& place, const std::string& name)
	{
		m_Waiting.reset();
		GetControl(place) = name;
		ActionEntry& action = m_Document.Actions[place.Action];
		BindingEntry& binding = action.Bindings[place.Binding];
		const VizEngine::InputDevice device = VizEngine::GetControls().at(name).Device;
		if (action.Type == s_Types[3] && binding.Speed == 0.0f && device != InputDevice::MouseMove && device != InputDevice::MouseWheel) binding.Speed = s_UsualSpeed;

		// Up, down, left, right: one after the other
		if (const size_t next = place.Part + 1; next < binding.Controls.size() && binding.Controls[next].second.empty()) Wait({ place.Action, place.Binding, next });
	}
}
