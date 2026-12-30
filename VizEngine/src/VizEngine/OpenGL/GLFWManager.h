// VizEngine/src/VizEngine/OpenGL/GLFWManager.h
// Chapter 6: Window and Context — GLFW window lifecycle.
// Chapter 21: Input System — connects Input, scroll callback added.
// Chapter 25: Event System — GLFW callbacks dispatch events.
// Chapter 54: Debug and Release Builds — debug context on request.
// Chapter 64: Input Actions — Escape no longer closes the window, Input hears of each press.
// Chapter 67c: Preferences — waits for events, starts maximized.
// Chapter 67e: Scene Documents — the title can change, and the window can stay open.
// Chapter 72e: Importing Files — files that are dropped on the window.
// Chapter 73: Project Settings — fullscreen, a fixed size and an icon.

#pragma once

#include <string>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "VizEngine/Core.h"
#include "VizEngine/Events/Event.h"

namespace VizEngine
{
    struct Image;

    class VizEngine_API GLFWManager
    {
    public:
        GLFWManager(unsigned int width, unsigned int height, const std::string& title, bool debugContext = false,
            bool maximized = false);
        ~GLFWManager();

        void PollEvents();
        void WaitEvents(double seconds);  // Returns after the first event, or when the time is over (Chapter 67c)
        void ProcessInput();
        bool WindowShouldClose();
        void KeepOpen();                          // After WindowShouldClose() (Chapter 67e)
        void SetTitle(const std::string& title);  // Chapter 67e
        void SwapBuffers();

        // Chapter 73
        void SetFullscreen(bool fullscreen);  // On the screen that shows the window, with the size that this screen has
        bool IsFullscreen() const;
        void SetResizable(bool resizable);    // By the user
        void SetIcon(const Image& image);     // Not on Wayland, where it comes from the file that starts the program
        GLFWwindow* GetWindow() const;

        void SetEventCallback(const EventCallbackFn& callback) { m_EventCallback = callback; }

    private:
        GLFWwindow* m_Window;
        EventCallbackFn m_EventCallback;

        struct Place { int X = 0, Y = 0, Width = 0, Height = 0; bool IsMaximized = false; };
        Place m_PlaceBefore;  // Fullscreen (Chapter 73)

        static void FramebufferSizeCallback(GLFWwindow* window, int width, int height);
        static void KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
        static void MouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
        static void ScrollCallback(GLFWwindow* window, double xoffset, double yoffset);
        static void CursorPosCallback(GLFWwindow* window, double xpos, double ypos);
        static void WindowCloseCallback(GLFWwindow* window);
        static void WindowFocusCallback(GLFWwindow* window, int focused);
        static void CharCallback(GLFWwindow* window, unsigned int codepoint);
        static void DropCallback(GLFWwindow* window, int count, const char** paths);  // Chapter 72e
        void Init(unsigned int width, unsigned int height, const std::string& title, bool debugContext, bool maximized);
        void Shutdown();
    };
}
