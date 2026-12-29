// VizEngine/src/VizEngine/GUI/UIManager.cpp

#include "UIManager.h"
#include "VizEngine/Core/Input.h"
#include "VizEngine/Core/Paths.h"
#include "VizEngine/Events/Event.h"
#include "VizEngine/Log.h"

#include <cstdarg>
#include <set>
#include <utility>
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_internal.h"  // The order of windows (Chapter 71g)
#include "misc/cpp/imgui_stdlib.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

namespace VizEngine
{
	// Chapter 67b
	void ReportImGuiMistake(const char* condition, const char* file, int line)
	{
		// The same mistake usually happens in each frame
		static std::set<std::pair<std::string, int>> s_Known;
		if (s_Known.insert({ file, line }).second)
			VP_CORE_ERROR("ImGui: {} ({}:{})", condition, file, line);
#ifdef VP_DEBUG_BUILD
		VP_DEBUG_BREAK();
#endif
	}

	UIManager::UIManager(GLFWwindow* window)
	{
		Init(window);
	}

	UIManager::~UIManager()
	{
		Shutdown();
	}

	void UIManager::OnEvent(Event& e)
	{
		// If ImGui wants keyboard, consume keyboard events
		if (WantsKeyboard() && e.IsInCategory(EventCategoryKeyboard))
		{
			e.Handled = true;
		}

		// If ImGui wants mouse, consume mouse events
		if (WantsMouse() && e.IsInCategory(EventCategoryMouse))
		{
			e.Handled = true;
		}
	}

	bool UIManager::WantsKeyboard() const
	{
		return m_GameArea ? !m_GameArea->HasKeyboard : ImGui::GetIO().WantCaptureKeyboard;
	}

	bool UIManager::WantsMouse() const
	{
		return m_GameArea ? !m_GameArea->HasMouse : ImGui::GetIO().WantCaptureMouse;
	}

	void UIManager::BeginFrame()
	{
		// A captured cursor has no place, but ImGui gets one, and would move other panels with the wheel (Chapter 67b)
		ImGuiIO& io = ImGui::GetIO();
		if (Input::IsCursorCaptured())
			io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
		else
			io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;

		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
	}

	void UIManager::Render()
	{
		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	}

	// A game can have a window "Console", and so can the editor around it. For ImGui, they would be the same one (Chapter 71g)
	std::string UIManager::GetWindowName(const std::string& name) const
	{
		return m_GameArea ? name + "###Of the game: " + name : name;
	}

	void UIManager::StartWindow(const std::string& windowName)
	{
		ImGui::Begin(GetWindowName(windowName).c_str());
	}

	void UIManager::StartFixedWindow(const std::string& windowName, float width, float height)
	{
		ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);
		ImGui::Begin(GetWindowName(windowName).c_str(), nullptr, ImGuiWindowFlags_NoResize);
	}

	void UIManager::EndWindow()
	{
		ImGui::End();
	}

	void UIManager::SetNextWindowPlace(float x, float y, float width, float height)
	{
		ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);
	}

	void UIManager::StartOverlay(const std::string& windowName)
	{
		// The last argument says which point of the window is at this position: its top right corner
		// An area without a size puts it to the left of the window, where nobody sees it (Chapter 71g)
		const GameArea area = m_GameArea.value_or(GameArea{ 0.0f, 0.0f, ImGui::GetIO().DisplaySize.x, 0.0f });
		ImGui::SetNextWindowPos(ImVec2(area.X + area.Width - 10.0f, area.Y + 10.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
		ImGui::SetNextWindowBgAlpha(0.6f);
		ImGui::Begin(GetWindowName(windowName).c_str(), nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs
			| ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
		// The click that gives the input to the game also brings its panel to the front of this text (Chapter 71g)
		if (m_GameArea && m_GameArea->HasKeyboard)
			ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
	}

	bool UIManager::StartSection(const char* label, bool openAtFirst)
	{
		// Unlike CollapsingHeader(), a tree node makes its label a part of the ID of every widget inside
		const bool open = ImGui::TreeNodeEx(label, ImGuiTreeNodeFlags_Framed
			| (openAtFirst ? ImGuiTreeNodeFlags_DefaultOpen : ImGuiTreeNodeFlags_None));
		// Keep room for the labels to the right of the widgets, however narrow the window is
		if (open)
			ImGui::PushItemWidth(-10.0f * ImGui::GetFontSize());
		return open;
	}

	void UIManager::EndSection()
	{
		ImGui::PopItemWidth();
		ImGui::TreePop();
	}

	// =========================================================================
	// ImGui Widget Wrappers
	// =========================================================================

	void UIManager::Text(const char* fmt, ...)
	{
		va_list args;
		va_start(args, fmt);
		ImGui::TextV(fmt, args);
		va_end(args);
	}

	void UIManager::ErrorText(const char* fmt, ...)
	{
		va_list args;
		va_start(args, fmt);
		ImGui::TextColoredV(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), fmt, args);
		va_end(args);
	}

	void UIManager::Separator()
	{
		ImGui::Separator();
	}

	void UIManager::SameLine()
	{
		ImGui::SameLine();
	}

	void UIManager::Tooltip(const std::string& text)
	{
		ImGui::SetItemTooltip("%s", text.c_str());
	}

	bool UIManager::Button(const char* label)
	{
		return ImGui::Button(label);
	}

	bool UIManager::Checkbox(const char* label, bool* value)
	{
		return ImGui::Checkbox(label, value);
	}

	bool UIManager::SliderFloat(const char* label, float* value, float min, float max)
	{
		return ImGui::SliderFloat(label, value, min, max);
	}

	bool UIManager::DragFloat(const char* label, float* value, float speed)
	{
		return ImGui::DragFloat(label, value, speed);
	}

	bool UIManager::DragInt(const char* label, int* value, int min, int max)
	{
		return ImGui::DragInt(label, value, 0.1f, min, max);
	}

	bool UIManager::DragFloat3(const char* label, float* values, float speed, float min, float max)
	{
		return ImGui::DragFloat3(label, values, speed, min, max);
	}

	bool UIManager::InputText(const char* label, std::string& text)
	{
		return ImGui::InputText(label, &text);
	}

	bool UIManager::InputID(const char* label, std::string& id)
	{
		return ImGui::InputText(label, &id, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_ElideLeft);
	}

	bool UIManager::ColorEdit3(const char* label, float* color)
	{
		return ImGui::ColorEdit3(label, color);
	}

	bool UIManager::ColorEdit4(const char* label, float* color)
	{
		return ImGui::ColorEdit4(label, color);
	}

	bool UIManager::CollapsingHeader(const char* label)
	{
		return ImGui::CollapsingHeader(label);
	}

	bool UIManager::SliderInt(const char* label, int* value, int min, int max)
	{
		// AlwaysClamp: Ctrl and a click allow typing a number, also one outside the limits (Chapter 55b)
		return ImGui::SliderInt(label, value, min, max, "%d", ImGuiSliderFlags_AlwaysClamp);
	}

	bool UIManager::Selectable(const char* label, bool selected)
	{
		return ImGui::Selectable(label, selected);
	}

	bool UIManager::Combo(const char* label, int* currentItem, const char* const items[], int itemCount)
	{
		return ImGui::Combo(label, currentItem, items, itemCount);
	}

	void UIManager::Image(void* textureID, float width, float height)
	{
		// OpenGL textures are bottom-left origin, but ImGui expects top-left.
		// We flip the UV coordinates: ImVec2(0, 1) to ImVec2(1, 0).
		ImGui::Image(textureID, ImVec2(width, height), ImVec2(0, 1), ImVec2(1, 0));
	}

	// =========================================================================
	// Private Methods
	// =========================================================================

	void UIManager::Init(GLFWwindow* window)
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGui::StyleColorsDark();

		// Without a user folder ImGui writes no file
		m_IniFile = Paths::ToUtf8(Paths::GetUserFile(".imgui.ini"));
		ImGui::GetIO().IniFilename = m_IniFile.empty() ? nullptr : m_IniFile.c_str();

		ImGui_ImplGlfw_InitForOpenGL(window, true);
		ImGui_ImplOpenGL3_Init("#version 460");
	}

	void UIManager::Shutdown()
	{
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();
	}
}
