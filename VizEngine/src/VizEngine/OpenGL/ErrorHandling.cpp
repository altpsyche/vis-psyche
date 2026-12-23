#include "ErrorHandling.h"
#include <glad/glad.h>
#include "VizEngine/Log.h"

namespace VizEngine
{
	namespace ErrorHandling
	{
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

			switch (severity)
			{
				case GL_DEBUG_SEVERITY_HIGH:
					VP_CORE_ERROR("[GL {} {}] ({}): {}", sourceStr, type, id, message);
					break;
				case GL_DEBUG_SEVERITY_MEDIUM:
					VP_CORE_WARN("[GL {} {}] ({}): {}", sourceStr, type, id, message);
					break;
				default:
					VP_CORE_TRACE("[GL {} {}] ({}): {}", sourceStr, type, id, message);
					break;
			}
		}

		void HandleErrors()
		{
			glEnable(GL_DEBUG_OUTPUT);
			glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
			glDebugMessageCallback(GLDebugCallback, nullptr);
			glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
			VP_CORE_TRACE("OpenGL debug output enabled");
		}
	}
}
