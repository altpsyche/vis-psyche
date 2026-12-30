// VizEngine/src/VizEngine/Core/InputActions.h
// Chapter 64: Input Actions — names for what the player can do. A file says which keys do it.
// Chapter 73b: Editing Actions — names for all controls, a dead zone for each action, and answers for an editor.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/Core/FileWatch.h"
#include "glm.hpp"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace VizEngine
{
	enum class ActionType
	{
		Button,  // Pressed, held, released
		Axis,    // From -1 to 1
		Vector,  // Two axes, never longer than 1
		Motion   // How far something moved in this frame. It has no limit
	};

	enum class InputDevice
	{
		Key,
		MouseButton,
		MouseMove,
		MouseWheel,
		GamepadButton,
		GamepadStick,
		GamepadTrigger
	};

	// One thing on a device that a finger can move
	struct InputControl
	{
		InputDevice Device = InputDevice::Key;
		int Code = 0;  // A KeyCode, MouseCode, GamepadButton and so on
		float DeadZone = 0.0f;  // Of a stick or a trigger (Chapter 73b)
	};

	struct InputBinding
	{
		InputControl Control;
		glm::vec2 Direction = glm::vec2(1.0f, 0.0f);  // Where a key or a trigger points to. Sticks and the mouse know it
		float Speed = 0.0f;                           // Only for Motion: distance per second. 0 if the device reports a distance
		bool Blocked = true;                          // Until it is released once
	};

	struct ActionState
	{
		bool Pressed = false;
		bool Held = false;
		bool Released = false;
		glm::vec2 Value = glm::vec2(0.0f);
	};

	struct InputAction
	{
		ActionType Type = ActionType::Button;
		float Threshold = 0.5f;  // A button is held from here on (Chapter 73b)
		std::vector<InputBinding> Bindings;
		ActionState Frame;  // Since the last frame
		ActionState Step;   // Since the last fixed step
	};

	// What the actions need to know about a frame. The engine fills it in
	struct InputFrame
	{
		float UnscaledDelta = 0.0f;
		bool GameRuns = true;  // False if no game time passes
		bool UIWantsKeyboard = false;
		bool UIWantsMouse = false;
		std::function<glm::vec2(InputControl)> Read;  // Up and right are positive. Keys are (1, 0) or (0, 0)
	};

	// ----- The names in the file (Chapter 73b) -----

	/** Such as "Space". The names never change, because they are in files. */
	VizEngine_API const std::map<std::string, InputControl>& GetControls();
	VizEngine_API std::string GetControlName(const InputControl& control);  // Empty if it has none

	VizEngine_API std::optional<ActionType> FindActionType(const std::string& name);  // Such as "button"

	/**
	 * Does this control fit an action of this type?
	 * @param part "control", or a direction such as "up"
	 * @return Why not, or an empty text
	 */
	VizEngine_API std::string CheckControl(ActionType type, const std::string& part, const InputControl& control, float speed);

	/**
	 * Game code asks for an action such as "Jump", and not for a key.
	 *
	 * In OnFixedUpdate(), all functions answer for the time since the last fixed step. So exactly one
	 * step sees each press, no matter how many steps a frame has.
	 *
	 * An unknown name gives a warning, and the answer is that nothing happens.
	 */
	class VizEngine_API InputActions
	{
	public:
		bool IsPressed(const std::string& name) const;
		bool IsHeld(const std::string& name) const;
		bool IsReleased(const std::string& name) const;

		float GetAxis(const std::string& name) const;

		/** For Vector and Motion. Do not multiply a Motion by the frame time, it is a distance already. */
		glm::vec2 GetVector(const std::string& name) const;

		const std::map<std::string, InputAction>& GetAll() const { return m_Actions; }

		/**
		 * Replace all actions with those of a file. If it has a mistake, the old ones stay.
		 * A project without this file has no actions.
		 */
		bool Load(const std::filesystem::path& file);
		void ReloadChanged();                         // As for shaders and assets (Chapter 57)
		bool IsFileBroken() const { return m_IsFileBroken; }

		// For Engine::Run()
		void Update(const InputFrame& frame);
		void BeginStep();
		void EndSteps();
		static glm::vec2 ReadDevice(InputControl control);

	private:
		const ActionState& Get(const std::string& name, ActionType type, ActionType otherType) const;
		void ForgetStep();

		std::map<std::string, InputAction> m_Actions;
		mutable std::set<std::string> m_Warned;  // One warning for each name, not one per frame
		bool m_InStep = false;
		bool m_HadStep = false;

		std::filesystem::path m_File;
		FileWatch m_Watch;
		bool m_IsFileBroken = false;
	};
}
