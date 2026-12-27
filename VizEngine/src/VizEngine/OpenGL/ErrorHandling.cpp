// VizEngine/src/VizEngine/OpenGL/ErrorHandling.cpp

#include "ErrorHandling.h"
#include "VizEngine/Log.h"
#include <glad/glad.h>

#include <algorithm>
#include <string>
#include <unordered_map>

namespace VizEngine
{
    namespace ErrorHandling
    {
        static bool s_BreakOnError = false;

        static void APIENTRY GLDebugCallback(
            GLenum source, GLenum type, GLuint id, GLenum severity,
            GLsizei length, const GLchar* message, const void* userParam)
        {
            (void)length;
            (void)userParam;

            if (severity == GL_DEBUG_SEVERITY_NOTIFICATION)
                return;

            const char* sourceStr = "Unknown";
            switch (source)
            {
                case GL_DEBUG_SOURCE_API: sourceStr = "API"; break;
                case GL_DEBUG_SOURCE_SHADER_COMPILER: sourceStr = "Shader"; break;
            }

            const char* typeStr = "Other";
            switch (type)
            {
                case GL_DEBUG_TYPE_ERROR: typeStr = "Error"; break;
                case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: typeStr = "Deprecated"; break;
                case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR: typeStr = "Undefined behavior"; break;
                case GL_DEBUG_TYPE_PORTABILITY: typeStr = "Portability"; break;
                case GL_DEBUG_TYPE_PERFORMANCE: typeStr = "Performance"; break;
            }

            // A wrong call in the game loop comes back in every frame and would fill the log file
            constexpr int maxRepeats = 3;
            static std::unordered_map<std::string, int> s_Counts;
            const int count = ++s_Counts[message];

            if (count <= maxRepeats) switch (severity)
            {
                case GL_DEBUG_SEVERITY_HIGH:
                    VP_CORE_ERROR("[GL {} {}] ({}): {}", sourceStr, typeStr, id, message);
                    break;
                case GL_DEBUG_SEVERITY_MEDIUM:
                    VP_CORE_WARN("[GL {} {}] ({}): {}", sourceStr, typeStr, id, message);
                    break;
                default:
                    VP_CORE_TRACE("[GL {} {}] ({}): {}", sourceStr, typeStr, id, message);
                    break;
            }
            if (count == maxRepeats)
                VP_CORE_WARN("[GL] The last message is not shown again");

            // Only wrong calls. An error in a shader file is no reason to stop
            if (s_BreakOnError && source == GL_DEBUG_SOURCE_API && type == GL_DEBUG_TYPE_ERROR)
                VP_DEBUG_BREAK();
        }

        void HandleErrors(bool breakOnError)
        {
            s_BreakOnError = breakOnError;
            glEnable(GL_DEBUG_OUTPUT);
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            glDebugMessageCallback(GLDebugCallback, nullptr);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
            VP_CORE_TRACE("OpenGL debug output enabled");
        }

        void SetLabel(unsigned int type, unsigned int id, const std::string& name)
        {
            if (id == 0) return;  // For example a texture whose file is missing

            // A name that is too long is an error. The end of a path says more than its start
            GLint maxLength = 0;
            glGetIntegerv(GL_MAX_LABEL_LENGTH, &maxLength);
            const size_t length = std::min(name.size(), static_cast<size_t>(maxLength - 1));
            glObjectLabel(type, id, -1, name.c_str() + name.size() - length);
        }
    }
}
