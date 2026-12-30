// VizEngine/src/VizEngine/Core/Input.cpp

#include "Input.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cctype>
#include <cstring>

namespace VizEngine
{
    // Array size constants
    static constexpr int MAX_KEYS = 512;
    static constexpr int MAX_MOUSE_BUTTONS = 8;

    // Static member definitions
    GLFWwindow* Input::s_Window = nullptr;
    bool Input::s_CurrentKeys[MAX_KEYS] = { false };
    bool Input::s_PreviousKeys[MAX_KEYS] = { false };
    bool Input::s_CurrentMouseButtons[MAX_MOUSE_BUTTONS] = { false };
    bool Input::s_PreviousMouseButtons[MAX_MOUSE_BUTTONS] = { false };
    glm::vec2 Input::s_MousePosition = glm::vec2(0.0f);
    glm::vec2 Input::s_LastMousePosition = glm::vec2(0.0f);
    float Input::s_ScrollDelta = 0.0f;
    bool Input::s_FirstMouse = true;
    bool Input::s_NewKeys[MAX_KEYS] = { false };
    bool Input::s_NewMouseButtons[MAX_MOUSE_BUTTONS] = { false };
    std::optional<KeyCode> Input::s_TakenKey;
    bool Input::s_CursorCaptured = false;
    bool Input::s_WantsCursor = false;
    std::optional<bool> Input::s_OverruledCursor;
    bool Input::s_GamepadConnected = false;
    bool Input::s_GamepadButtons[15] = { false };
    float Input::s_GamepadAxes[6] = { 0.0f };

    void Input::Init(GLFWwindow* window)
    {
        s_Window = window;
        
        // Note: Scroll callback is registered by GLFWManager
        // GLFWManager.cpp calls Input::ScrollCallback to update s_ScrollDelta
        
        // Initialize mouse position
        double x, y;
        glfwGetCursorPos(window, &x, &y);
        s_MousePosition = glm::vec2(static_cast<float>(x), static_cast<float>(y));
        s_LastMousePosition = s_MousePosition;
    }

    void Input::Update()
    {
        // Copy current state to previous state
        std::memcpy(s_PreviousKeys, s_CurrentKeys, sizeof(s_CurrentKeys));
        std::memcpy(s_PreviousMouseButtons, s_CurrentMouseButtons, sizeof(s_CurrentMouseButtons));
        
        // Update current key states. GLFW has no keys below GLFW_KEY_SPACE or above GLFW_KEY_LAST
        for (int key = GLFW_KEY_SPACE; key <= GLFW_KEY_LAST; key++)
        {
            s_CurrentKeys[key] = s_NewKeys[key] || (glfwGetKey(s_Window, key) == GLFW_PRESS);
        }
        
        // Chapter 73
        if (s_TakenKey)
        {
            bool& isHeld = s_CurrentKeys[static_cast<int>(*s_TakenKey)];
            if (!isHeld) s_TakenKey.reset();
            isHeld = false;
        }

        // Update current mouse button states
        for (int button = 0; button < MAX_MOUSE_BUTTONS; button++)
        {
            s_CurrentMouseButtons[button] = s_NewMouseButtons[button] || (glfwGetMouseButton(s_Window, button) == GLFW_PRESS);
        }
        std::memset(s_NewKeys, 0, sizeof(s_NewKeys));
        std::memset(s_NewMouseButtons, 0, sizeof(s_NewMouseButtons));
        
        // Update mouse position
        s_LastMousePosition = s_MousePosition;
        double x, y;
        glfwGetCursorPos(s_Window, &x, &y);
        s_MousePosition = glm::vec2(static_cast<float>(x), static_cast<float>(y));
        
        // Handle first mouse movement (avoid large delta on first frame)
        if (s_FirstMouse)
        {
            s_LastMousePosition = s_MousePosition;
            s_FirstMouse = false;
        }

        UpdateGamepad();
    }

    void Input::EndFrame()
    {
        // Reset scroll delta after frame processing
        // Called at the end of the frame, when the scroll data has been used
        s_ScrollDelta = 0.0f;
    }

    bool Input::IsKeyPressed(KeyCode key)
    {
        int k = static_cast<int>(key);
        if (k < 0 || k >= MAX_KEYS) return false;
        return s_CurrentKeys[k] && !s_PreviousKeys[k];
    }

    bool Input::IsKeyHeld(KeyCode key)
    {
        int k = static_cast<int>(key);
        if (k < 0 || k >= MAX_KEYS) return false;
        return s_CurrentKeys[k];
    }

    bool Input::IsKeyReleased(KeyCode key)
    {
        int k = static_cast<int>(key);
        if (k < 0 || k >= MAX_KEYS) return false;
        return !s_CurrentKeys[k] && s_PreviousKeys[k];
    }

    void Input::TakeKey(KeyCode key)
    {
        s_TakenKey = key;
    }

    std::string Input::GetKeyLabel(KeyCode key)
    {
        const char* name = glfwGetKeyName(static_cast<int>(key), 0);
        std::string label = name ? name : "";
        if (label.size() == 1) label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
        return label;
    }

    bool Input::IsMouseButtonPressed(MouseCode button)
    {
        int b = static_cast<int>(button);
        if (b < 0 || b >= MAX_MOUSE_BUTTONS) return false;
        return s_CurrentMouseButtons[b] && !s_PreviousMouseButtons[b];
    }

    bool Input::IsMouseButtonHeld(MouseCode button)
    {
        int b = static_cast<int>(button);
        if (b < 0 || b >= MAX_MOUSE_BUTTONS) return false;
        return s_CurrentMouseButtons[b];
    }

    bool Input::IsMouseButtonReleased(MouseCode button)
    {
        int b = static_cast<int>(button);
        if (b < 0 || b >= MAX_MOUSE_BUTTONS) return false;
        return !s_CurrentMouseButtons[b] && s_PreviousMouseButtons[b];
    }

    glm::vec2 Input::GetMousePosition()
    {
        return s_MousePosition;
    }

    glm::vec2 Input::GetMouseDelta()
    {
        return s_MousePosition - s_LastMousePosition;
    }

    float Input::GetScrollDelta()
    {
        return s_ScrollDelta;
    }

    void Input::ScrollCallback(GLFWwindow* window, double xoffset, double yoffset)
    {
        (void)window;
        (void)xoffset;
        s_ScrollDelta += static_cast<float>(yoffset);  // Accumulates during frame
    }

    // Update() looks once per frame. In a slow frame, a key can go down and up in between (Chapter 64)
    void Input::KeyCallback(int key, int action)
    {
        if (action == GLFW_PRESS && key >= 0 && key < MAX_KEYS)  // Unknown keys have the number -1
            s_NewKeys[key] = true;
    }

    void Input::MouseButtonCallback(int button, int action)
    {
        if (action == GLFW_PRESS && button >= 0 && button < MAX_MOUSE_BUTTONS)
            s_NewMouseButtons[button] = true;
    }

    void Input::SetCursorCaptured(bool captured)
    {
        s_WantsCursor = captured;
        ApplyCursor();
    }

    // Chapter 71g
    void Input::OverruleCursor(std::optional<bool> captured)
    {
        s_OverruledCursor = captured;
        ApplyCursor();
    }

    void Input::ApplyCursor()
    {
        const bool captured = s_OverruledCursor.value_or(s_WantsCursor);
        if (captured == s_CursorCaptured) return;
        s_CursorCaptured = captured;
        glfwSetInputMode(s_Window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);

        // GLFW puts a freed cursor back to its old place. That is no movement of the mouse
        const glm::vec2 delta = GetMouseDelta();
        double x, y;
        glfwGetCursorPos(s_Window, &x, &y);
        s_MousePosition = glm::vec2(static_cast<float>(x), static_cast<float>(y));
        s_LastMousePosition = s_MousePosition - delta;
    }

    void Input::UpdateGamepad()
    {
        GLFWgamepadstate state = {};
        s_GamepadConnected = false;
        for (int id = GLFW_JOYSTICK_1; id <= GLFW_JOYSTICK_LAST && !s_GamepadConnected; id++)
            s_GamepadConnected = glfwGetGamepadState(id, &state) == GLFW_TRUE;

        // Keys go only to the window with the focus, a gamepad to all programs
        const bool active = s_GamepadConnected && glfwGetWindowAttrib(s_Window, GLFW_FOCUSED);
        for (int i = 0; i <= GLFW_GAMEPAD_BUTTON_LAST; i++)
            s_GamepadButtons[i] = active && state.buttons[i] == GLFW_PRESS;
        for (int i = 0; i <= GLFW_GAMEPAD_AXIS_LAST; i++)
            s_GamepadAxes[i] = active ? state.axes[i] : 0.0f;

        // GLFW gives -1 for a trigger that nobody touches
        for (int i : { GLFW_GAMEPAD_AXIS_LEFT_TRIGGER, GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER })
            s_GamepadAxes[i] = active ? 0.5f * (state.axes[i] + 1.0f) : 0.0f;
    }

    bool Input::IsGamepadButtonHeld(GamepadButton button)
    {
        return s_GamepadButtons[static_cast<int>(button)];
    }

    glm::vec2 Input::GetGamepadStick(GamepadStick stick, float deadZone)
    {
        const int first = stick == GamepadStick::Left ? GLFW_GAMEPAD_AXIS_LEFT_X : GLFW_GAMEPAD_AXIS_RIGHT_X;
        return ApplyDeadZone(glm::vec2(s_GamepadAxes[first], -s_GamepadAxes[first + 1]), deadZone);  // In GLFW, down is positive
    }

    float Input::GetGamepadTrigger(GamepadTrigger trigger)
    {
        return s_GamepadAxes[trigger == GamepadTrigger::Left ? GLFW_GAMEPAD_AXIS_LEFT_TRIGGER : GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER];
    }

    glm::vec2 Input::ApplyDeadZone(const glm::vec2& stick, float deadZone)
    {
        const float length = glm::length(stick);
        if (length <= deadZone) return glm::vec2(0.0f);

        // Begin with 0 at the edge of the zone, not with a jump
        const float strength = std::min((length - deadZone) / (1.0f - deadZone), 1.0f);
        return stick / length * strength;
    }

}  // namespace VizEngine
