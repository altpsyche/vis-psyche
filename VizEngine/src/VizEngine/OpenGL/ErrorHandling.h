// VizEngine/src/VizEngine/OpenGL/ErrorHandling.h
// Chapter 6: Window and Context — OpenGL debug output callback that logs errors and warnings.
// Chapter 54: Debug and Release Builds — break on an error, names for OpenGL objects.

#pragma once

#include "VizEngine/Core.h"
#include <string>

namespace VizEngine
{
    namespace ErrorHandling
    {
        /**
         * Log the messages of OpenGL.
         * @param breakOnError Stop inside the wrong call, for a debugger (Chapter 54)
         */
        VizEngine_API void HandleErrors(bool breakOnError = false);

        /**
         * Give an OpenGL object a name that tools such as RenderDoc show (Chapter 54).
         * @param type Kind of object, for example GL_TEXTURE or GL_PROGRAM
         */
        VizEngine_API void SetLabel(unsigned int type, unsigned int id, const std::string& name);
    }
}
