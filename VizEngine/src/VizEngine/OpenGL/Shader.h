// VizEngine/src/VizEngine/OpenGL/Shader.h
// Chapter 10: Shader and Renderer — GLSL shader loader, compiler, and uniform setter.
// Chapter 46: Forward+ Rendering — compute shaders (#shader compute).
// Chapter 47: Deferred Rendering — #include "file" pastes a shared GLSL file.
// Chapter 55: Projects and Paths — paths begin with resources/ or assets/, also in #include.
// Chapter 57: Hot Reload — ReloadChanged, remembers the uniforms, right line numbers in errors.
// Chapter 58c: Sky and Atmosphere — GetBuildCount, for results that somebody keeps.

#pragma once

#include <glad/glad.h>
#include <string>
#include <fstream>
#include <sstream>
#include <set>
#include <unordered_map>
#include <variant>
#include <vector>
#include "glm.hpp"
#include "VizEngine/Core.h"
#include "VizEngine/Core/FileWatch.h"

namespace VizEngine
{
    // Sources from one .shader file: either vertex and fragment, or compute alone (Chapter 46).
    struct ShaderPrograms
    {
        std::string VertexProgram;
        std::string FragmentProgram;
        std::string ComputeProgram;
        std::vector<std::string> Files;  // The .shader file and what it includes (Chapter 57)
    };

    class VizEngine_API Shader
    {
    public:
        Shader(const std::string& shaderFile);
        ~Shader();

        // No copying
        Shader(const Shader&) = delete;
        Shader& operator=(const Shader&) = delete;

        // Allow moving
        Shader(Shader&& other) noexcept;
        Shader& operator=(Shader&& other) noexcept;

        void Bind() const;
        void Unbind() const;

        /**
         * Load every shader again whose file or included file was written (Chapter 57).
         * If the new version has an error, the old one stays.
         */
        static void ReloadChanged();

        /**
         * The shaders that still use an old version, because the new one has an error (Chapter 57).
         */
        static std::set<std::string> GetBrokenFiles();

        /**
         * Goes up whenever a shader was loaded or reloaded (Chapter 58c). Who keeps the result of
         * a shader can see from this number that it may be out of date.
         */
        static int GetBuildCount();

        // Uniform setters
        void SetBool(const std::string& name, bool value);
        void SetInt(const std::string& name, int value);
        void SetFloat(const std::string& name, float value);
        void SetVec2(const std::string& name, const glm::vec2& value);
        void SetVec3(const std::string& name, const glm::vec3& value);
        void SetVec4(const std::string& name, const glm::vec4& value);
        void SetMatrix3fv(const std::string& name, const glm::mat3& matrix);
        void SetMatrix4fv(const std::string& name, const glm::mat4& matrix);

    private:
        std::string m_shaderPath;
        unsigned int m_program;

        // A new program starts with all uniforms at 0, so keep what we have sent (Chapter 57)
        struct Uniform
        {
            int Location = -1;
            std::variant<int, float, glm::vec2, glm::vec3, glm::vec4, glm::mat3, glm::mat4> Value;
        };
        std::unordered_map<std::string, Uniform> m_Uniforms;

        FileWatch m_Watch;
        bool m_IsBroken = false;

        // Parses, compiles and links. Returns 0 on failure and does not touch the program in use
        unsigned int Build();
        void Reload();
        // Remembers the value and sends it
        void Set(const std::string& name, const decltype(Uniform::Value)& value);
        static void Upload(const Uniform& uniform);

        ShaderPrograms ShaderParser(const std::string& shaderFile);
        unsigned int CompileShader(unsigned int type, const std::string& source);
        unsigned int CreateShader(const std::string& vert, const std::string& frag);
        // Creates a program with a single compute stage (Chapter 46)
        unsigned int CreateComputeShader(const std::string& comp);
        int GetUniformLocation(const std::string& name);
        // Returns true on success, false on error
        bool CheckCompileErrors(unsigned int shader, std::string type);
    };
}
