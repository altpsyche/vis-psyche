// Tests/src/InputActionsTests.cpp
// Chapter 64: Input Actions — with devices that the tests control. Works without a window.
// Chapter 73b: Editing Actions — the file as an editor sees it, and dead zones.

#include <doctest.h>

#include <VizEngine/Core/Input.h>
#include <VizEngine/Core/InputActions.h>
#include <VizEngine/Core/InputFile.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>

using namespace VizEngine;

namespace
{
	constexpr int Space = static_cast<int>(KeyCode::Space);
	constexpr int W = static_cast<int>(KeyCode::W);
	constexpr int D = static_cast<int>(KeyCode::D);
	constexpr int S = static_cast<int>(KeyCode::S);

	// Actions from a text, and devices without a window
	struct Player
	{
		std::filesystem::path File = std::filesystem::temp_directory_path() / "vizengine-test-input.json";
		InputActions Actions;
		std::map<std::pair<InputDevice, int>, glm::vec2> Devices;
		InputFrame Frame;

		Player()
		{
			Frame.UnscaledDelta = 0.01f;
			Frame.Read = [this](InputControl control)
			{
				const auto found = Devices.find({ control.Device, control.Code });
				return found == Devices.end() ? glm::vec2(0.0f) : found->second;
			};
			Load(R"({
				"Jump": { "type": "button", "bindings": [ "Space", "GamepadA", "RightTrigger" ] },
				"Lift": { "type": "axis", "bindings": [ { "negative": "Q", "positive": "E" }, "RightTrigger" ] },
				"Move": { "type": "vector", "bindings": [ { "up": "W", "down": "S", "left": "A", "right": "D" }, "LeftStick" ] },
				"Look": { "type": "motion", "bindings": [ "MouseMove", { "control": "RightStick", "speed": 600 } ] }
			})");
			Update();  // Everything is released once
		}
		~Player()
		{
			std::error_code ignored;
			std::filesystem::remove(File, ignored);
		}

		bool Load(const std::string& text)
		{
			std::ofstream(File) << text;
			return Actions.Load(File);
		}
		void Set(InputDevice device, int code, glm::vec2 value) { Devices[{ device, code }] = value; }
		void Key(int key, bool held) { Set(InputDevice::Key, key, glm::vec2(held ? 1.0f : 0.0f, 0.0f)); }
		void Update() { Actions.Update(Frame); }

		// How many of the steps of this frame see the press
		int CountInSteps(int steps)
		{
			int count = 0;
			for (int i = 0; i < steps; i++)
			{
				Actions.BeginStep();
				count += Actions.IsPressed("Jump") ? 1 : 0;
			}
			Actions.EndSteps();
			return count;
		}
	};
}

TEST_CASE("A button is pressed for one frame, then held, then released for one frame")
{
	Player player;
	player.Key(Space, true);
	player.Update();
	CHECK(player.Actions.IsPressed("Jump"));
	CHECK(player.Actions.IsHeld("Jump"));

	player.Update();
	CHECK_FALSE(player.Actions.IsPressed("Jump"));
	CHECK(player.Actions.IsHeld("Jump"));

	// A second control for the same action is no second press, and one of both is enough to hold it
	player.Set(InputDevice::GamepadButton, 0, { 1.0f, 0.0f });
	player.Update();
	CHECK_FALSE(player.Actions.IsPressed("Jump"));
	player.Key(Space, false);
	player.Update();
	CHECK(player.Actions.IsHeld("Jump"));

	player.Set(InputDevice::GamepadButton, 0, { 0.0f, 0.0f });
	player.Update();
	CHECK(player.Actions.IsReleased("Jump"));
	player.Update();
	CHECK_FALSE(player.Actions.IsReleased("Jump"));
}

TEST_CASE("A trigger is a button from the middle on, and an axis")
{
	Player player;
	player.Set(InputDevice::GamepadTrigger, 1, { 0.4f, 0.0f });
	player.Update();
	CHECK_FALSE(player.Actions.IsHeld("Jump"));
	CHECK(player.Actions.GetAxis("Lift") == doctest::Approx(0.4f));

	player.Set(InputDevice::GamepadTrigger, 1, { 0.6f, 0.0f });
	player.Update();
	CHECK(player.Actions.IsPressed("Jump"));
}

TEST_CASE("A vector is never longer than 1")
{
	Player player;
	player.Key(W, true);
	player.Update();
	CHECK(player.Actions.GetVector("Move") == glm::vec2(0.0f, 1.0f));

	player.Key(D, true);
	player.Set(InputDevice::GamepadStick, 0, { 0.0f, 0.5f });
	player.Update();
	CHECK(glm::length(player.Actions.GetVector("Move")) == doctest::Approx(1.0f));

	// Half a push stays half
	player.Key(W, false);
	player.Key(D, false);
	player.Update();
	CHECK(player.Actions.GetVector("Move") == glm::vec2(0.0f, 0.5f));

	player.Key(W, true);
	player.Key(S, true);
	player.Set(InputDevice::GamepadStick, 0, { 0.0f, 0.0f });
	player.Update();
	CHECK(player.Actions.GetVector("Move") == glm::vec2(0.0f));
}

TEST_CASE("A motion is the same distance at every frame rate")
{
	for (int frames : { 10, 100 })
	{
		Player player;
		player.Frame.UnscaledDelta = 1.0f / static_cast<float>(frames);
		player.Set(InputDevice::GamepadStick, 1, { 0.5f, 0.0f });
		float distance = 0.0f;
		for (int i = 0; i < frames; i++)
		{
			player.Update();
			distance += player.Actions.GetVector("Look").x;
		}
		CHECK(distance == doctest::Approx(300.0f));  // Half of 600 for one second
	}

	// The mouse reports a distance already
	Player player;
	player.Set(InputDevice::MouseMove, 0, { 7.0f, -3.0f });
	player.Update();
	CHECK(player.Actions.GetVector("Look") == glm::vec2(7.0f, -3.0f));
}

TEST_CASE("Exactly one fixed step sees a press")
{
	Player player;
	player.Key(Space, true);

	SUBCASE("Three steps in this frame")
	{
		player.Update();
		CHECK(player.CountInSteps(3) == 1);
		CHECK(player.Actions.IsPressed("Jump"));  // OnUpdate() comes later and sees it too
		player.Update();
		CHECK(player.CountInSteps(3) == 0);
	}
	SUBCASE("No step in this frame, and the key is up again before the next one")
	{
		player.Update();
		CHECK(player.CountInSteps(0) == 0);
		player.Key(Space, false);
		player.Update();
		CHECK_FALSE(player.Actions.IsPressed("Jump"));
		CHECK(player.CountInSteps(1) == 1);
	}
}

TEST_CASE("Motion adds up until the next fixed step")
{
	Player player;
	player.Set(InputDevice::MouseMove, 0, { 2.0f, 0.0f });
	player.Update();
	player.Actions.EndSteps();
	player.Update();

	player.Actions.BeginStep();
	CHECK(player.Actions.GetVector("Look").x == doctest::Approx(4.0f));
	player.Actions.BeginStep();
	CHECK(player.Actions.GetVector("Look").x == 0.0f);
	player.Actions.EndSteps();
	CHECK(player.Actions.GetVector("Look").x == doctest::Approx(2.0f));
}

TEST_CASE("A press in a pause does not wait for the end of the pause")
{
	Player player;
	player.Frame.GameRuns = false;
	player.Key(Space, true);
	player.Update();
	CHECK(player.Actions.IsPressed("Jump"));  // A menu can still use it
	player.Actions.EndSteps();

	player.Frame.GameRuns = true;
	player.Update();
	CHECK(player.CountInSteps(1) == 0);
}

TEST_CASE("The user interface takes the keyboard")
{
	Player player;
	player.Frame.UIWantsKeyboard = true;
	player.Key(Space, true);
	player.Update();
	CHECK_FALSE(player.Actions.IsPressed("Jump"));

	// The panel is done, but the key is still down. It was meant for the panel
	player.Frame.UIWantsKeyboard = false;
	player.Update();
	CHECK_FALSE(player.Actions.IsHeld("Jump"));

	player.Key(Space, false);
	player.Update();
	player.Key(Space, true);
	player.Update();
	CHECK(player.Actions.IsPressed("Jump"));

	// A held key is released when a panel takes over. The gamepad is not blocked
	player.Frame.UIWantsKeyboard = true;
	player.Update();
	CHECK(player.Actions.IsReleased("Jump"));
	player.Set(InputDevice::GamepadButton, 0, { 1.0f, 0.0f });
	player.Update();
	CHECK(player.Actions.IsPressed("Jump"));
}

TEST_CASE("Wrong names and wrong types do nothing")
{
	Player player;
	player.Key(W, true);
	player.Update();
	CHECK_FALSE(player.Actions.IsHeld("Jmup"));
	CHECK_FALSE(player.Actions.IsHeld("Move"));
	CHECK(player.Actions.GetVector("Jump") == glm::vec2(0.0f));
}

TEST_CASE("Mistakes in the file")
{
	Player player;

	// Not readable: the old actions stay
	CHECK_FALSE(player.Load("{ \"Jump\": "));
	CHECK(player.Actions.IsFileBroken());
	CHECK(player.Actions.GetAll().size() == 4);

	// Single mistakes: the rest works
	CHECK(player.Load(R"({
		"Jump": { "type": "button", "bindings": [ "Spacebar", 5, "LeftStick", "Space" ] },
		"Move": { "type": "vector", "bindings": [ "MouseMove", "LeftStick" ] },
		"Look": { "type": "motion", "bindings": [ "RightStick", "MouseMove" ] },
		"Fly": { "type": "wings" },
		"Swim": 3,
		"Sit": { "type": "button" }
	})"));
	CHECK_FALSE(player.Actions.IsFileBroken());
	const auto& actions = player.Actions.GetAll();
	CHECK(actions.size() == 4);
	CHECK(actions.at("Jump").Bindings.size() == 1);
	CHECK(actions.at("Move").Bindings.size() == 1);
	CHECK(actions.at("Look").Bindings.size() == 1);
	CHECK(actions.at("Sit").Bindings.empty());
}

TEST_CASE("A stick starts with 0 at the edge of its dead zone")
{
	CHECK(Input::ApplyDeadZone({ 0.0f, 0.0f }) == glm::vec2(0.0f));
	CHECK(Input::ApplyDeadZone({ 0.14f, 0.14f }) == glm::vec2(0.0f));
	CHECK(Input::ApplyDeadZone({ 0.21f, 0.0f }).x == doctest::Approx(0.0125f));
	CHECK(Input::ApplyDeadZone({ 0.0f, -1.0f }).y == doctest::Approx(-1.0f));
	CHECK(glm::length(Input::ApplyDeadZone({ 1.0f, 1.0f })) == doctest::Approx(1.0f));
}

// ----- Chapter 73b -----

TEST_CASE("The file is the same after reading and writing")
{
	const std::string text = R"({
  "Move": { "type": "vector", "bindings": [ { "up": "W", "down": "S", "left": "A", "right": "D" }, "LeftStick" ] },
  "Look": { "type": "motion", "deadZone": 0.3, "bindings": [ "MouseMove", { "control": "RightStick", "speed": 600 } ] },
  "Aim \"high\"": { "type": "wings", "bindings": [ "Spacebar" ] },
  "Sit": { "type": "button", "bindings": [] }
}
)";
	std::vector<ActionEntry> actions;
	REQUIRE(ReadInputFile(text, actions));
	REQUIRE(actions.size() == 4);
	CHECK(actions[0].Name == "Move");  // In the order of the file
	CHECK(actions[0].Bindings[0].Controls[1] == std::pair<std::string, std::string>("down", "S"));
	CHECK(actions[1].DeadZone == 0.3f);
	CHECK(actions[1].Bindings[1].Speed == 600.0f);
	CHECK(WriteInputFile(actions) == text);

	CHECK_FALSE(ReadInputFile("{ \"Jump\": ", actions));
	CHECK(actions.size() == 4);
	CHECK(ReadInputFile(" \n", actions));  // A new file
	CHECK(actions.empty());
	CHECK(WriteInputFile(actions) == "{\n}\n");
}

TEST_CASE("Each control has one name, and each code that a device can send has a control")
{
	for (const auto& [name, control] : GetControls())
	{
		CAPTURE(name);
		CHECK(GetControlName(control) == name);
	}
	CHECK(GetControlName({ InputDevice::Key, static_cast<int>(KeyCode::KPEnter) }) == "KeypadEnter");
	CHECK(GetControlName({ InputDevice::MouseButton, 3 }) == "Mouse4");
	CHECK(GetControlName({ InputDevice::Key, 1 }) == "");
	CHECK(FindActionType("axis") == ActionType::Axis);
	CHECK_FALSE(FindActionType("wings"));
}

TEST_CASE("An action can have a dead zone of its own")
{
	Player player;
	float asked = -1.0f;
	const auto read = player.Frame.Read;
	player.Frame.Read = [&](InputControl control)
	{
		if (control.Device == InputDevice::GamepadStick) asked = control.DeadZone;
		return read(control);
	};
	REQUIRE(player.Load(R"({
		"Move": { "type": "vector", "deadZone": 0.4, "bindings": [ "LeftStick" ] },
		"Jump": { "type": "button", "deadZone": 0.8, "bindings": [ "Space", "RightTrigger" ] }
	})"));
	player.Update();
	CHECK(asked == 0.4f);

	player.Set(InputDevice::GamepadTrigger, 1, { 0.7f, 0.0f });
	player.Update();
	CHECK_FALSE(player.Actions.IsHeld("Jump"));
	player.Set(InputDevice::GamepadTrigger, 1, { 0.9f, 0.0f });
	player.Update();
	CHECK(player.Actions.IsHeld("Jump"));

	REQUIRE(player.Load(R"({ "Move": { "type": "vector", "bindings": [ "LeftStick" ] }, "Jump": { "type": "button", "deadZone": 7, "bindings": [ "Space" ] } })"));
	player.Update();
	CHECK(asked == Input::DeadZone);
	player.Key(Space, true);
	player.Update();
	CHECK(player.Actions.IsHeld("Jump"));  // A key can always do it

	CHECK(Input::ApplyDeadZone({ 0.4f, 0.0f }, 0.4f) == glm::vec2(0.0f));
	CHECK(Input::ApplyDeadZone({ 0.7f, 0.0f }, 0.4f).x == doctest::Approx(0.5f));
	CHECK(Input::ApplyDeadZone({ 0.0f, 0.0f }, 0.0f) == glm::vec2(0.0f));
}

TEST_CASE("A direction needs a type that has it")
{
	const InputControl key = GetControls().at("W");
	CHECK(CheckControl(ActionType::Vector, "up", key, 0.0f) == "");
	CHECK(CheckControl(ActionType::Axis, "negative", key, 0.0f) == "");
	CHECK(CheckControl(ActionType::Axis, "up", key, 0.0f) != "");
	CHECK(CheckControl(ActionType::Button, "up", key, 0.0f) != "");
	CHECK(CheckControl(ActionType::Button, "control", key, 0.0f) == "");
}
