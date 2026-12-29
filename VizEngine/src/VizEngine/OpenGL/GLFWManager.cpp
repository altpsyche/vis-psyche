// VizEngine/src/VizEngine/OpenGL/GLFWManager.cpp

#include "GLFWManager.h"
#include "VizEngine/Log.h"
#include "VizEngine/Core/Input.h"
#include "VizEngine/Events/ApplicationEvent.h"
#include "VizEngine/Events/KeyEvent.h"
#include "VizEngine/Events/MouseEvent.h"

#include <stdexcept>

namespace VizEngine
{
    GLFWManager::GLFWManager(unsigned int width, unsigned int height, const std::string& title, bool debugContext, bool maximized)
        : m_Window(nullptr)
    {
        Init(width, height, title, debugContext, maximized);
    }

    GLFWManager::~GLFWManager()
    {
        Shutdown();
    }

    void GLFWManager::Init(unsigned int width, unsigned int height, const std::string& title, bool debugContext, bool maximized)
    {
        // Initialize GLFW
        if (!glfwInit())
        {
            VP_CORE_ERROR("Failed to initialize GLFW");
            throw std::runtime_error("Failed to initialize GLFW");
        }
        VP_CORE_TRACE("GLFW initialized");

        // OpenGL version hints
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, debugContext ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_MAXIMIZED, maximized ? GLFW_TRUE : GLFW_FALSE);  // Chapter 67c

        // Create window
        m_Window = glfwCreateWindow(width, height, title.c_str(), NULL, NULL);
        if (!m_Window)
        {
            VP_CORE_ERROR("Failed to create GLFW window");
            glfwTerminate();
            throw std::runtime_error("Failed to create GLFW window");
        }

        VP_CORE_INFO("Window created: {}x{} - '{}'", width, height, title);

        // Make context current
        glfwMakeContextCurrent(m_Window);

        // Store this pointer for callbacks
        glfwSetWindowUserPointer(m_Window, this);

        // Set callbacks
        glfwSetFramebufferSizeCallback(m_Window, FramebufferSizeCallback);
        glfwSetKeyCallback(m_Window, KeyCallback);
        glfwSetCharCallback(m_Window, CharCallback);
        glfwSetMouseButtonCallback(m_Window, MouseButtonCallback);
        glfwSetScrollCallback(m_Window, ScrollCallback);
        glfwSetCursorPosCallback(m_Window, CursorPosCallback);
        glfwSetWindowCloseCallback(m_Window, WindowCloseCallback);
        glfwSetWindowFocusCallback(m_Window, WindowFocusCallback);
        glfwSetDropCallback(m_Window, DropCallback);  // Chapter 72e

        // Initialize Input system with the new window
        Input::Init(m_Window);
    }

    void GLFWManager::Shutdown()
    {
        if (m_Window)
        {
            glfwDestroyWindow(m_Window);
            m_Window = nullptr;
        }
        glfwTerminate();
        VP_CORE_TRACE("GLFW terminated");
    }

    void GLFWManager::ProcessInput()
    {
        // What Escape does is a decision of the application (Chapter 64)
        Input::Update();
    }

    bool GLFWManager::WindowShouldClose()
    {
        return glfwWindowShouldClose(m_Window);
    }

    void GLFWManager::KeepOpen()
    {
        glfwSetWindowShouldClose(m_Window, GLFW_FALSE);
    }

    void GLFWManager::SetTitle(const std::string& title)
    {
        glfwSetWindowTitle(m_Window, title.c_str());
    }

    void GLFWManager::PollEvents()
    {
        glfwPollEvents();
    }

    void GLFWManager::WaitEvents(double seconds)
    {
        glfwWaitEventsTimeout(seconds);
    }

    void GLFWManager::SwapBuffers()
    {
        glfwSwapBuffers(m_Window);
    }

    GLFWwindow* GLFWManager::GetWindow() const
    {
        return m_Window;
    }

    void GLFWManager::FramebufferSizeCallback(GLFWwindow* window, int width, int height)
    {
        glViewport(0, 0, width, height);

        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (manager && manager->m_EventCallback)
        {
            WindowResizeEvent event(width, height);
            manager->m_EventCallback(event);
        }
    }

    void GLFWManager::KeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
    {
        (void)scancode;
        (void)mods;
        Input::KeyCallback(key, action);

        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (!manager || !manager->m_EventCallback)
            return;

        switch (action)
        {
            case GLFW_PRESS:
            {
                KeyPressedEvent event(static_cast<KeyCode>(key), false);
                manager->m_EventCallback(event);
                break;
            }
            case GLFW_RELEASE:
            {
                KeyReleasedEvent event(static_cast<KeyCode>(key));
                manager->m_EventCallback(event);
                break;
            }
            case GLFW_REPEAT:
            {
                KeyPressedEvent event(static_cast<KeyCode>(key), true);
                manager->m_EventCallback(event);
                break;
            }
        }
    }

    void GLFWManager::MouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
    {
        (void)mods;
        Input::MouseButtonCallback(button, action);

        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (!manager || !manager->m_EventCallback)
            return;

        switch (action)
        {
            case GLFW_PRESS:
            {
                MouseButtonPressedEvent event(static_cast<MouseCode>(button));
                manager->m_EventCallback(event);
                break;
            }
            case GLFW_RELEASE:
            {
                MouseButtonReleasedEvent event(static_cast<MouseCode>(button));
                manager->m_EventCallback(event);
                break;
            }
        }
    }

    void GLFWManager::ScrollCallback(GLFWwindow* window, double xoffset, double yoffset)
    {
        // Forward to the Input system for polling (camera zoom)
        Input::ScrollCallback(window, xoffset, yoffset);

        // Fire an event for event-driven handling
        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (manager && manager->m_EventCallback)
        {
            MouseScrolledEvent event(static_cast<float>(xoffset), static_cast<float>(yoffset));
            manager->m_EventCallback(event);
        }
    }

    void GLFWManager::CursorPosCallback(GLFWwindow* window, double xpos, double ypos)
    {
        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (manager && manager->m_EventCallback)
        {
            MouseMovedEvent event(static_cast<float>(xpos), static_cast<float>(ypos));
            manager->m_EventCallback(event);
        }
    }

    void GLFWManager::WindowCloseCallback(GLFWwindow* window)
    {
        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (manager && manager->m_EventCallback)
        {
            WindowCloseEvent event;
            manager->m_EventCallback(event);
        }
    }

    // Chapter 72e
    void GLFWManager::DropCallback(GLFWwindow* window, int count, const char** paths)
    {
        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (manager && manager->m_EventCallback)
        {
            FileDropEvent event(std::vector<std::string>(paths, paths + count));  // GLFW frees its own ones after this call
            manager->m_EventCallback(event);
        }
    }

    void GLFWManager::WindowFocusCallback(GLFWwindow* window, int focused)
    {
        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (manager && manager->m_EventCallback)
        {
            if (focused)
            {
                WindowFocusEvent event;
                manager->m_EventCallback(event);
            }
            else
            {
                WindowLostFocusEvent event;
                manager->m_EventCallback(event);
            }
        }
    }

    void GLFWManager::CharCallback(GLFWwindow* window, unsigned int codepoint)
    {
        auto* manager = static_cast<GLFWManager*>(glfwGetWindowUserPointer(window));
        if (manager && manager->m_EventCallback)
        {
            KeyTypedEvent event(codepoint);  // Pass uint32_t directly, no cast
            manager->m_EventCallback(event);
        }
    }

}  // namespace VizEngine
