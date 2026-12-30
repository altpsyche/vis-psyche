// Editor/src/Panels/ActionsPage.h
// Chapter 73b: Editing Actions — a page of the project settings: actions, their keys, and a test.

#pragma once

#include "Core/ActionDocument.h"
#include "Core/Theme.h"
#include "Picker.h"

#include <VizEngine/Core/InputActions.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace Editor
{
	class ActionsPage
	{
	public:
		/** A path from the folder of the project. */
		std::function<void(const std::string& file, int line)> OpenCode;

		explicit ActionsPage(TextHistory& history);

		void Draw(const Theme& theme);

		/** In each frame, after Draw(). @param isVisible Has Draw() run in this frame? @return What went wrong, or an empty text */
		std::string Update(bool isVisible);

		void Read();  // After an undo

		/** It waits for a control, or tests the actions. Then no key is a command, and gamepads have to be read. */
		bool TakesInput() const { return m_Waiting || m_IsTesting; }

	private:
		// The place of a control: action, binding and part
		struct Place
		{
			size_t Action = 0, Binding = 0, Part = 0;
			bool operator==(const Place&) const = default;
		};

		void DrawTools();
		void DrawAction(size_t index);
		void DrawName(size_t index);
		void DrawLines(const std::string& name);
		void DrawBinding(size_t action, size_t binding);
		void DrawControl(const Place& place);
		void DrawTest(const VizEngine::ActionEntry& entry);
		void DrawUnknown();

		void AddBinding(size_t action, const std::vector<std::string>& parts);
		void Wait(const Place& place);
		void ReadControl();
		void SetControl(const Place& place, const std::string& name);
		std::string& GetControl(const Place& place) { return m_Document.Actions[place.Action].Bindings[place.Binding].Controls[place.Part].second; }

		ActionDocument m_Document;
		std::vector<VizEngine::ActionEntry> m_Usual;  // For the menu
		std::map<std::string, std::set<std::string>> m_Users;
		ActionWatch m_Code;
		Picker m_Picker;
		char m_Search[128] = "";
		double m_NextLook = 0.0;

		std::optional<Place> m_Waiting;
		std::set<std::string> m_Held;     // Since the waiting has begun. They do not count until they are released
		bool m_IsOnField = false;         // The mouse is on the control that waits
		bool m_IgnoresClick = false;      // Until the left button is up again

		// While somebody types a name
		std::optional<size_t> m_Typed;
		std::string m_Name;
		std::string m_Fault;

		std::optional<size_t> m_Removed;  // After the loop over the actions
		std::optional<size_t> m_New;      // Gets the keyboard

		bool m_IsTesting = false;
		VizEngine::InputActions m_Test;
		const Theme* m_Theme = nullptr;   // While it is drawn
	};
}
