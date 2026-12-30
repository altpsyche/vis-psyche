// VizEngine/src/VizEngine/Core/Input.h
// Chapter 21: Input System — static polling for keyboard state, mouse position, and scroll delta.
// Chapter 64: Input Actions — gamepad, captured cursor, and very short presses are no longer lost.
// Chapter 71g: Game View — an editor can overrule what the game wants to do with the cursor.
// Chapter 73: Project Settings — the engine can keep a key for itself.
// Chapter 73b: Editing Actions — a dead zone of another size.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"

#include <optional>
#include <string>

struct GLFWwindow;

namespace VizEngine
{
    // Key codes - abstraction over GLFW key codes
    enum class KeyCode : int
    {
        // Printable keys
        Space = 32,
        Apostrophe = 39,
        Comma = 44,
        Minus = 45,
        Period = 46,
        Slash = 47,

        D0 = 48, D1, D2, D3, D4, D5, D6, D7, D8, D9,

        Semicolon = 59,
        Equal = 61,

        A = 65, B, C, D, E, F, G, H, I, J, K, L, M,
        N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

        LeftBracket = 91,
        Backslash = 92,
        RightBracket = 93,
        GraveAccent = 96,

        // Function keys
        Escape = 256,
        Enter = 257,
        Tab = 258,
        Backspace = 259,
        Insert = 260,
        Delete = 261,
        Right = 262,
        Left = 263,
        Down = 264,
        Up = 265,
        PageUp = 266,
        PageDown = 267,
        Home = 268,
        End = 269,
        CapsLock = 280,
        ScrollLock = 281,
        NumLock = 282,
        PrintScreen = 283,
        Pause = 284,

        F1 = 290, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,

        // Keypad
        KP0 = 320, KP1, KP2, KP3, KP4, KP5, KP6, KP7, KP8, KP9,
        KPDecimal = 330,
        KPDivide = 331,
        KPMultiply = 332,
        KPSubtract = 333,
        KPAdd = 334,
        KPEnter = 335,
        KPEqual = 336,

        // Modifiers
        LeftShift = 340,
        LeftControl = 341,
        LeftAlt = 342,
        LeftSuper = 343,
        RightShift = 344,
        RightControl = 345,
        RightAlt = 346,
        RightSuper = 347,
        Menu = 348
    };

    enum class MouseCode : int
    {
        Button0 = 0,  // Left
        Button1 = 1,  // Right
        Button2 = 2,  // Middle
        Button3 = 3,
        Button4 = 4,
        Button5 = 5,
        Button6 = 6,
        Button7 = 7,

        Left = Button0,
        Right = Button1,
        Middle = Button2
    };

    // The first gamepad, with the names of an Xbox controller (Chapter 64). Same order as in GLFW
    enum class GamepadButton : int
    {
        A, B, X, Y,
        LeftBumper, RightBumper,
        Back, Start, Guide,
        LeftStick, RightStick,  // Pressed down
        DpadUp, DpadRight, DpadDown, DpadLeft
    };

    enum class GamepadStick : int { Left, Right };
    enum class GamepadTrigger : int { Left, Right };

    class VizEngine_API Input
    {
    public:
        static void Init(GLFWwindow* window);
        static void Update();    // Call once per frame, after polling events
        static void EndFrame();  // Call at the end of the frame, resets scroll delta

        // Keyboard
        static bool IsKeyPressed(KeyCode key);   // Just pressed this frame
        static bool IsKeyHeld(KeyCode key);      // Currently held
        static bool IsKeyReleased(KeyCode key);  // Just released this frame

        // Nobody hears of this key until the user has released it (Chapter 73)
        static void TakeKey(KeyCode key);

        // What is printed on this key, such as "Z" for KeyCode::W on a French keyboard. Empty for keys without a letter (Chapter 73b)
        static std::string GetKeyLabel(KeyCode key);

        // Mouse buttons
        static bool IsMouseButtonPressed(MouseCode button);
        static bool IsMouseButtonHeld(MouseCode button);
        static bool IsMouseButtonReleased(MouseCode button);

        // Mouse position
        static glm::vec2 GetMousePosition();
        static glm::vec2 GetMouseDelta();

        // Scroll
        static float GetScrollDelta();

        // Hide the cursor and keep it in the window, so that the mouse can move on forever (Chapter 64)
        static void SetCursorCaptured(bool captured);
        static bool IsCursorCaptured() { return s_CursorCaptured; }

        // For an editor around the game: captured or free, whatever the game wants. None: the wish of the
        // game counts again, also one from long ago (Chapter 71g)
        static void OverruleCursor(std::optional<bool> captured);

        // Gamepad (Chapter 64)

        // A stick never rests exactly in the middle. Closer than this counts as the middle
        static constexpr float DeadZone = 0.2f;

        static bool IsGamepadConnected() { return s_GamepadConnected; }
        static bool IsGamepadButtonHeld(GamepadButton button);
        // Right and up are positive, and the length is at most 1
        static glm::vec2 GetGamepadStick(GamepadStick stick, float deadZone = DeadZone);
        // From 0 to 1
        static float GetGamepadTrigger(GamepadTrigger trigger);

        static glm::vec2 ApplyDeadZone(const glm::vec2& stick, float deadZone = DeadZone);

        // GLFW callbacks (called by GLFWManager)
        static void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset);
        static void KeyCallback(int key, int action);
        static void MouseButtonCallback(int button, int action);

    private:
        static void UpdateGamepad();
        static void ApplyCursor();

        static GLFWwindow* s_Window;
        static bool s_CurrentKeys[512];
        static bool s_PreviousKeys[512];
        static bool s_CurrentMouseButtons[8];
        static bool s_PreviousMouseButtons[8];
        static glm::vec2 s_MousePosition;
        static glm::vec2 s_LastMousePosition;
        static float s_ScrollDelta;
        static bool s_FirstMouse;

        // Pressed since the last frame, even if it is already released again (Chapter 64)
        static bool s_NewKeys[512];
        static bool s_NewMouseButtons[8];
        static std::optional<KeyCode> s_TakenKey;  // Chapter 73
        static bool s_CursorCaptured;
        static bool s_WantsCursor;  // The game (Chapter 71g)
        static std::optional<bool> s_OverruledCursor;

        static bool s_GamepadConnected;
        static bool s_GamepadButtons[15];
        static float s_GamepadAxes[6];  // Two for each stick, one for each trigger
    };

}  // namespace VizEngine
