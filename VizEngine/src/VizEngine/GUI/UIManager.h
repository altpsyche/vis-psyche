// VizEngine/src/VizEngine/GUI/UIManager.h
// Chapter 16: Dear ImGui — ImGui integration wrapper (context, frames, widget helpers).
// Chapter 23: Engine and Game Loop — widget wrappers added, so that applications do not need ImGui.
// Chapter 26: Advanced Lifecycle — OnEvent marks events that ImGui uses as handled. WantsKeyboard and WantsMouse for polled input.
// Chapters 27, 32, 39, 40: Image, CollapsingHeader, Combo and SliderInt added.
// Chapter 50: Render Path Comparison — default window places, overlay and sections added.
// Chapter 55: Projects and Paths — imgui.ini is in the user folder.
// Chapter 57: Hot Reload — ErrorText added.
// Chapter 58: Component Registry — DragFloat, DragInt, InputText and InputID added.
// Chapter 67b: The Editor Program — panels ignore the mouse while the cursor is captured.
// Chapter 67c: Preferences — Tooltip added.
// Chapter 71g: Game View — the game can have a part of the window, and an editor decides about its input.

#pragma once

#include <optional>
#include <string>
#include "VizEngine/Core.h"

// Forward declaration - avoid exposing GLFW to consumers
struct GLFWwindow;

namespace VizEngine
{
	// Forward declaration for event handling
	class Event;

	/** Where the picture of the game is, in the units of ImGui. Without a size, nobody sees it (Chapter 71g). */
	struct GameArea
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Width = 0.0f;
		float Height = 0.0f;
		bool HasKeyboard = false;
		bool HasMouse = false;
	};

	/**
	 * Manages ImGui integration with the engine.
	 * Provides wrapper methods so client applications don't need direct ImGui access.
	 * This avoids DLL boundary issues with ImGui's global context.
	 */
	class VizEngine_API UIManager
	{
	public:
		UIManager(GLFWwindow* window);
		~UIManager();

		// Non-copyable (owns ImGui context state)
		UIManager(const UIManager&) = delete;
		UIManager& operator=(const UIManager&) = delete;

		// Event handling - marks events as Handled if ImGui wants them
		void OnEvent(Event& e);

		// For code that polls Input: true while ImGui uses the keyboard or the mouse.
		// Inside of an editor, the game area says it (Chapter 71g)
		bool WantsKeyboard() const;
		bool WantsMouse() const;

		/** For an editor. None: the game has the whole window. */
		void SetGameArea(const std::optional<GameArea>& area) { m_GameArea = area; }

		// Frame lifecycle
		void BeginFrame();
		void Render();

		// Window helpers
		void StartWindow(const std::string& windowName);
		void StartFixedWindow(const std::string& windowName, float width, float height);
		void EndWindow();

		// Chapter 50
		// Place and size of the next window at its first start. After that, the .imgui.ini file remembers them
		void SetNextWindowPlace(float x, float y, float width, float height);
		// Text over the picture of the game, in the top right corner. Ignores the mouse. Close it with EndWindow()
		void StartOverlay(const std::string& windowName);
		// A collapsible part of a window. Call EndSection() only if this returns true.
		// Widgets in different sections may have the same label
		bool StartSection(const char* label, bool openAtFirst = false);
		void EndSection();

		// =========================================================================
		// ImGui Widget Wrappers
		// These forward to ImGui internally so consumers don't need ImGui access
		// =========================================================================
		
		// Text and labels
		void Text(const char* fmt, ...);
		void ErrorText(const char* fmt, ...);  // In red (Chapter 57)
		void Separator();
		void SameLine();
		void Tooltip(const std::string& text);  // For the last widget, while the mouse rests on it (Chapter 67c)

		// Input widgets
		bool Button(const char* label);
		bool Checkbox(const char* label, bool* value);
		bool SliderFloat(const char* label, float* value, float min, float max);
		bool DragFloat(const char* label, float* value, float speed = 0.1f);
		bool DragInt(const char* label, int* value, int min = 0, int max = 0);  // Both 0: no limits
		bool DragFloat3(const char* label, float* values, float speed = 0.1f, float min = 0.0f, float max = 0.0f);
		
		// Text (Chapter 58)
		bool InputText(const char* label, std::string& text);
		// For the ID of an asset: true only after Enter, and a long text shows its end
		bool InputID(const char* label, std::string& id);

		// Color editors
		bool ColorEdit3(const char* label, float* color);
		bool ColorEdit4(const char* label, float* color);

		// Layout
		bool CollapsingHeader(const char* label);
		
		// Integers
		bool SliderInt(const char* label, int* value, int min, int max);

		// Selection
		bool Selectable(const char* label, bool selected);
		bool Combo(const char* label, int* currentItem, const char* const items[], int itemCount);

		// Images
		void Image(void* textureID, float width, float height);

	private:
		void Init(GLFWwindow* window);
		void Shutdown();
		std::string GetWindowName(const std::string& name) const;  // Chapter 71g

		std::string m_IniFile;  // ImGui keeps only a pointer to it (Chapter 55)
		std::optional<GameArea> m_GameArea;  // Chapter 71g
	};
}
