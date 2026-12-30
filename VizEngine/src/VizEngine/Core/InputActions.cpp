// VizEngine/src/VizEngine/Core/InputActions.cpp

#include "InputActions.h"
#include "Input.h"
#include "InputFile.h"
#include "Paths.h"
#include "VizEngine/Log.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <optional>

namespace fs = std::filesystem;

namespace VizEngine
{
	// =========================================================================
	// The names in the file
	// =========================================================================
	static const char* const s_TypeNames[] = { "button", "axis", "vector", "motion" };  // In the order of the enum

	template <typename Code>
	static InputControl Control(InputDevice device, Code code)
	{
		return { device, static_cast<int>(code) };
	}

	static std::map<std::string, InputControl> MakeControlNames()
	{
		std::map<std::string, InputControl> names = {
			{ "MouseLeft", Control(InputDevice::MouseButton, MouseCode::Left) },
			{ "MouseRight", Control(InputDevice::MouseButton, MouseCode::Right) },
			{ "MouseMiddle", Control(InputDevice::MouseButton, MouseCode::Middle) },
			{ "MouseMove", Control(InputDevice::MouseMove, 0) },
			{ "MouseWheel", Control(InputDevice::MouseWheel, 0) },
			{ "LeftStick", Control(InputDevice::GamepadStick, GamepadStick::Left) },
			{ "RightStick", Control(InputDevice::GamepadStick, GamepadStick::Right) },
			{ "LeftTrigger", Control(InputDevice::GamepadTrigger, GamepadTrigger::Left) },
			{ "RightTrigger", Control(InputDevice::GamepadTrigger, GamepadTrigger::Right) }
		};

		static const std::pair<const char*, KeyCode> keys[] = {
			{ "Space", KeyCode::Space }, { "Apostrophe", KeyCode::Apostrophe }, { "Comma", KeyCode::Comma },
			{ "Minus", KeyCode::Minus }, { "Period", KeyCode::Period }, { "Slash", KeyCode::Slash },
			{ "Semicolon", KeyCode::Semicolon }, { "Equal", KeyCode::Equal },
			{ "LeftBracket", KeyCode::LeftBracket }, { "Backslash", KeyCode::Backslash },
			{ "RightBracket", KeyCode::RightBracket }, { "GraveAccent", KeyCode::GraveAccent },
			{ "Escape", KeyCode::Escape }, { "Enter", KeyCode::Enter }, { "Tab", KeyCode::Tab },
			{ "Backspace", KeyCode::Backspace }, { "Insert", KeyCode::Insert }, { "Delete", KeyCode::Delete },
			{ "Right", KeyCode::Right }, { "Left", KeyCode::Left }, { "Down", KeyCode::Down }, { "Up", KeyCode::Up },
			{ "PageUp", KeyCode::PageUp }, { "PageDown", KeyCode::PageDown }, { "Home", KeyCode::Home }, { "End", KeyCode::End },
			{ "LeftShift", KeyCode::LeftShift }, { "LeftControl", KeyCode::LeftControl }, { "LeftAlt", KeyCode::LeftAlt },
			{ "RightShift", KeyCode::RightShift }, { "RightControl", KeyCode::RightControl }, { "RightAlt", KeyCode::RightAlt },
			// Chapter 73b
			{ "CapsLock", KeyCode::CapsLock }, { "ScrollLock", KeyCode::ScrollLock }, { "NumLock", KeyCode::NumLock },
			{ "PrintScreen", KeyCode::PrintScreen }, { "Pause", KeyCode::Pause }, { "Menu", KeyCode::Menu },
			{ "LeftSuper", KeyCode::LeftSuper }, { "RightSuper", KeyCode::RightSuper },
			{ "KeypadDecimal", KeyCode::KPDecimal }, { "KeypadDivide", KeyCode::KPDivide }, { "KeypadMultiply", KeyCode::KPMultiply },
			{ "KeypadSubtract", KeyCode::KPSubtract }, { "KeypadAdd", KeyCode::KPAdd }, { "KeypadEnter", KeyCode::KPEnter }, { "KeypadEqual", KeyCode::KPEqual }
		};
		for (const auto& [name, key] : keys)
			names[name] = Control(InputDevice::Key, key);

		// These have consecutive numbers
		for (int i = 0; i < 26; i++)
			names[std::string(1, static_cast<char>('A' + i))] = { InputDevice::Key, static_cast<int>(KeyCode::A) + i };
		for (int i = 0; i < 10; i++)
			names[std::to_string(i)] = { InputDevice::Key, static_cast<int>(KeyCode::D0) + i };
		for (int i = 0; i < 12; i++)
			names["F" + std::to_string(i + 1)] = { InputDevice::Key, static_cast<int>(KeyCode::F1) + i };
		// Chapter 73b
		for (int i = 0; i < 10; i++)
			names["Keypad" + std::to_string(i)] = { InputDevice::Key, static_cast<int>(KeyCode::KP0) + i };
		for (int i = 3; i < 8; i++)
			names["Mouse" + std::to_string(i + 1)] = { InputDevice::MouseButton, i };

		static const char* const buttons[] = {  // In the order of GamepadButton
			"GamepadA", "GamepadB", "GamepadX", "GamepadY", "LeftBumper", "RightBumper", "GamepadBack", "GamepadStart",
			"GamepadGuide", "LeftStickPress", "RightStickPress", "DpadUp", "DpadRight", "DpadDown", "DpadLeft"
		};
		for (int i = 0; i < static_cast<int>(std::size(buttons)); i++)
			names[buttons[i]] = { InputDevice::GamepadButton, i };
		return names;
	}

	// ----- Chapter 73b -----

	const std::map<std::string, InputControl>& GetControls()
	{
		static const std::map<std::string, InputControl> names = MakeControlNames();
		return names;
	}

	std::string GetControlName(const InputControl& control)
	{
		for (const auto& [name, each] : GetControls())
			if (each.Device == control.Device && each.Code == control.Code) return name;
		return "";
	}

	std::optional<ActionType> FindActionType(const std::string& name)
	{
		const auto type = std::find(std::begin(s_TypeNames), std::end(s_TypeNames), name);
		if (type == std::end(s_TypeNames)) return {};
		return static_cast<ActionType>(type - std::begin(s_TypeNames));
	}

	// =========================================================================
	// Reading the file
	// =========================================================================
	static bool HasTwoAxes(InputDevice device)
	{
		return device == InputDevice::MouseMove || device == InputDevice::MouseWheel || device == InputDevice::GamepadStick;
	}

	// At 1, nobody could ever leave it
	static float ClampZone(float zone) { return glm::clamp(zone, 0.0f, 0.95f); }

	static bool IsDistance(InputDevice device)
	{
		return device == InputDevice::MouseMove || device == InputDevice::MouseWheel;
	}

	std::string CheckControl(ActionType type, const std::string& part, const InputControl& control, float speed)
	{
		const bool isMotion = type == ActionType::Motion;
		if (type == ActionType::Button && part != "control") return "is a direction, and a button has none";
		if (type == ActionType::Axis && (part == "up" || part == "down")) return "is for \"" + part + "\", and an axis has only two directions";
		if (HasTwoAxes(control.Device) && !isMotion && type != ActionType::Vector) return "has two axes, so it does not fit";
		if (IsDistance(control.Device) && !isMotion) return "fits only the type \"motion\"";
		if (isMotion && !IsDistance(control.Device) && speed == 0.0f) return "needs a \"speed\"";
		return "";
	}

	// An entry is one control, a stick with a speed, or keys for directions
	static void ReadBinding(const BindingEntry& entry, const ActionEntry& from, InputAction& action)
	{
		static const std::map<std::string, glm::vec2> parts = {
			{ "control", { 1.0f, 0.0f } },
			{ "negative", { -1.0f, 0.0f } }, { "positive", { 1.0f, 0.0f } },
			{ "left", { -1.0f, 0.0f } }, { "right", { 1.0f, 0.0f } },
			{ "down", { 0.0f, -1.0f } }, { "up", { 0.0f, 1.0f } }
		};
		for (const auto& [part, name] : entry.Controls)
		{
			const auto direction = parts.find(part);
			if (direction == parts.end()) continue;
			const auto control = GetControls().find(name);
			const std::string fault = control == GetControls().end() ? "is no control" : CheckControl(action.Type, part, control->second, entry.Speed);
			if (!fault.empty())
			{
				VP_CORE_WARN("Input: \"{}\" {}, in the action \"{}\"", name, fault, from.Name);
				continue;
			}

			InputBinding binding{ control->second, direction->second };
			binding.Speed = entry.Speed;
			// Without an entry, a stick has the usual zone, and a trigger has none. For a button, it is the threshold
			const bool isStick = binding.Control.Device == InputDevice::GamepadStick;
			binding.Control.DeadZone = action.Type == ActionType::Button ? 0.0f : ClampZone(from.DeadZone.value_or(isStick ? Input::DeadZone : 0.0f));
			action.Bindings.push_back(binding);
		}
	}

	bool InputActions::Load(const fs::path& file)
	{
		if (file != m_File)
		{
			m_File = file;
			m_Watch = FileWatch();
			m_Watch.Add(file);
			m_Actions.clear();
		}
		m_IsFileBroken = false;

		std::error_code error;
		if (!fs::is_regular_file(file, error)) return false;

		std::ifstream stream(file);
		const std::string text(std::istreambuf_iterator<char>(stream), {});
		std::vector<ActionEntry> entries;  // Chapter 73b
		if (!ReadInputFile(text, entries))
		{
			VP_CORE_ERROR("{} is not a valid JSON object. The actions stay as they are", Paths::ToUtf8(file));
			m_IsFileBroken = true;
			return false;
		}

		std::map<std::string, InputAction> actions;
		for (const ActionEntry& entry : entries)
		{
			const auto type = FindActionType(entry.Type);
			if (!type)
			{
				VP_CORE_WARN("Input: the \"type\" of \"{}\" must be button, axis, vector or motion", entry.Name);
				continue;
			}

			InputAction& action = actions[entry.Name];
			action.Type = *type;
			if (entry.DeadZone) action.Threshold = ClampZone(*entry.DeadZone);
			for (const BindingEntry& binding : entry.Bindings)
				ReadBinding(binding, entry, action);
		}

		m_Actions = std::move(actions);
		m_Warned.clear();
		return true;
	}

	void InputActions::ReloadChanged()
	{
		if (m_Watch.HasChanged() && Load(m_File))
			VP_CORE_INFO("Reloaded: {}", Paths::ToUtf8(m_File));
	}

	// =========================================================================
	// Each frame
	// =========================================================================
	glm::vec2 InputActions::ReadDevice(InputControl control)
	{
		const auto button = [](bool held) { return glm::vec2(held ? 1.0f : 0.0f, 0.0f); };
		switch (control.Device)
		{
			case InputDevice::Key:            return button(Input::IsKeyHeld(static_cast<KeyCode>(control.Code)));
			case InputDevice::MouseButton:    return button(Input::IsMouseButtonHeld(static_cast<MouseCode>(control.Code)));
			case InputDevice::GamepadButton:  return button(Input::IsGamepadButtonHeld(static_cast<GamepadButton>(control.Code)));
			case InputDevice::GamepadStick:   return Input::GetGamepadStick(static_cast<GamepadStick>(control.Code), control.DeadZone);
			case InputDevice::GamepadTrigger: return Input::ApplyDeadZone(glm::vec2(Input::GetGamepadTrigger(static_cast<GamepadTrigger>(control.Code)), 0.0f), control.DeadZone);
			case InputDevice::MouseWheel:     return glm::vec2(0.0f, Input::GetScrollDelta());
			case InputDevice::MouseMove:
				// A free cursor points at something. Only a captured one looks around. On the screen, down is positive
				return Input::IsCursorCaptured() ? Input::GetMouseDelta() * glm::vec2(1.0f, -1.0f) : glm::vec2(0.0f);
		}
		return glm::vec2(0.0f);
	}

	void InputActions::Update(const InputFrame& frame)
	{
		for (auto& [name, action] : m_Actions)
		{
			glm::vec2 sum(0.0f);
			for (InputBinding& binding : action.Bindings)
			{
				const InputDevice device = binding.Control.Device;
				const glm::vec2 value = frame.Read(binding.Control);
				const bool isMouse = device == InputDevice::MouseButton || device == InputDevice::MouseMove || device == InputDevice::MouseWheel;

				// What was pressed for a panel stays with it until it is released. Without this, the Escape
				// that ends the input in a field would be a new press for the game one frame later
				if (value == glm::vec2(0.0f))
					binding.Blocked = false;
				else if ((device == InputDevice::Key && frame.UIWantsKeyboard) || (isMouse && frame.UIWantsMouse))
					binding.Blocked = true;
				if (binding.Blocked) continue;

				const glm::vec2 part = HasTwoAxes(device) ? value : value.x * binding.Direction;
				// A mouse says how far it moved, a stick how fast it wants to go
				const bool isSpeed = action.Type == ActionType::Motion && !IsDistance(device);
				sum += isSpeed ? part * binding.Speed * frame.UnscaledDelta : part;
			}

			if (action.Type == ActionType::Axis)
				sum = glm::clamp(sum, -1.0f, 1.0f);
			if (action.Type == ActionType::Vector && glm::length(sum) > 1.0f)
				sum = glm::normalize(sum);  // W and D together are not faster than W

			const bool held = sum.x > action.Threshold;  // A trigger can be pulled halfway
			action.Frame = { held && !action.Frame.Held, held, !held && action.Frame.Held, sum };

			// The next fixed step gets everything that happened since the last one
			action.Step.Pressed |= action.Frame.Pressed;
			action.Step.Released |= action.Frame.Released;
			action.Step.Held = held;
			action.Step.Value = action.Type == ActionType::Motion ? action.Step.Value + sum : sum;
		}

		// What the player does in a pause must not happen after it
		if (!frame.GameRuns)
			ForgetStep();
	}

	void InputActions::BeginStep()
	{
		if (m_HadStep)
			ForgetStep();  // The step before this one has seen it
		m_InStep = true;
		m_HadStep = true;
	}

	void InputActions::EndSteps()
	{
		if (m_HadStep)
			ForgetStep();
		m_InStep = false;
		m_HadStep = false;
	}

	void InputActions::ForgetStep()
	{
		for (auto& [name, action] : m_Actions)
		{
			action.Step.Pressed = false;
			action.Step.Released = false;
			if (action.Type == ActionType::Motion)
				action.Step.Value = glm::vec2(0.0f);
		}
	}

	// =========================================================================
	// Questions of the game
	// =========================================================================
	const ActionState& InputActions::Get(const std::string& name, ActionType type, ActionType otherType) const
	{
		const auto found = m_Actions.find(name);
		if (found != m_Actions.end() && (found->second.Type == type || found->second.Type == otherType))
			return m_InStep ? found->second.Step : found->second.Frame;

		if (m_Warned.insert(name).second)
			VP_CORE_WARN("Input: no action \"{}\" of the type \"{}\"", name, s_TypeNames[static_cast<int>(type)]);
		static const ActionState nothing;
		return nothing;
	}

	bool InputActions::IsPressed(const std::string& name) const
	{
		return Get(name, ActionType::Button, ActionType::Button).Pressed;
	}

	bool InputActions::IsHeld(const std::string& name) const
	{
		return Get(name, ActionType::Button, ActionType::Button).Held;
	}

	bool InputActions::IsReleased(const std::string& name) const
	{
		return Get(name, ActionType::Button, ActionType::Button).Released;
	}

	float InputActions::GetAxis(const std::string& name) const
	{
		return Get(name, ActionType::Axis, ActionType::Axis).Value.x;
	}

	glm::vec2 InputActions::GetVector(const std::string& name) const
	{
		return Get(name, ActionType::Vector, ActionType::Motion).Value;
	}
}
