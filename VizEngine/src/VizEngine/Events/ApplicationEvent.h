// VizEngine/src/VizEngine/Events/ApplicationEvent.h
// Chapter 25: Event System — WindowClose, WindowResize, and WindowFocus event types.
// Chapter 72e: Importing Files — FileDropEvent.

#pragma once

#include "Event.h"

#include <utility>
#include <vector>

namespace VizEngine
{
    class VizEngine_API WindowResizeEvent : public Event
    {
    public:
        WindowResizeEvent(int width, int height)
            : m_Width(width), m_Height(height) {}

        int GetWidth() const { return m_Width; }
        int GetHeight() const { return m_Height; }

        std::string ToString() const override
        {
            std::stringstream ss;
            ss << "WindowResizeEvent: " << m_Width << ", " << m_Height;
            return ss.str();
        }

        EVENT_CLASS_TYPE(WindowResize)
        EVENT_CLASS_CATEGORY(EventCategoryApplication)

    private:
        int m_Width, m_Height;
    };

    class VizEngine_API WindowCloseEvent : public Event
    {
    public:
        WindowCloseEvent() = default;

        EVENT_CLASS_TYPE(WindowClose)
        EVENT_CLASS_CATEGORY(EventCategoryApplication)
    };

    class VizEngine_API WindowFocusEvent : public Event
    {
    public:
        WindowFocusEvent() = default;

        EVENT_CLASS_TYPE(WindowFocus)
        EVENT_CLASS_CATEGORY(EventCategoryApplication)
    };

    class VizEngine_API WindowLostFocusEvent : public Event
    {
    public:
        WindowLostFocusEvent() = default;

        EVENT_CLASS_TYPE(WindowLostFocus)
        EVENT_CLASS_CATEGORY(EventCategoryApplication)
    };

    // Files or folders of another program were dropped on the window (Chapter 72e)
    class VizEngine_API FileDropEvent : public Event
    {
    public:
        explicit FileDropEvent(std::vector<std::string> paths)
            : m_Paths(std::move(paths)) {}

        const std::vector<std::string>& GetPaths() const { return m_Paths; }  // Complete, in UTF-8

        EVENT_CLASS_TYPE(FileDrop)
        EVENT_CLASS_CATEGORY(EventCategoryApplication)

    private:
        std::vector<std::string> m_Paths;
    };
}
