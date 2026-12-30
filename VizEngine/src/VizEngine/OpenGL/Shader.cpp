// VizEngine/src/VizEngine/OpenGL/Shader.cpp

#include "Shader.h"
#include "ErrorHandling.h"
#include "VizEngine/Log.h"
#include "VizEngine/Core/Files.h"
#include "VizEngine/Core/Paths.h"
#include <stdexcept>
#include <type_traits>

namespace VizEngine
{
    static std::vector<Shader*> s_Shaders;  // All that exist (Chapter 57)
    static int s_BuildCount = 0;            // Chapter 58c

    Shader::Shader(const std::string& shaderFile)
        : m_shaderPath(shaderFile), m_program(0)
    {
        m_program = Build();
        if (m_program == 0)
            throw std::runtime_error("Failed to load shader: " + shaderFile);

        // Last, because a constructor that throws has no destructor to take it off the list
        s_Shaders.push_back(this);
        VP_CORE_INFO("Shader created: {} (ID={})", shaderFile, m_program);
    }

    unsigned int Shader::Build()
    {
        // Parse the shader file
        m_Watch = {};
        const ShaderPrograms sources = ShaderParser(m_shaderPath);
        const bool isCompute = !sources.ComputeProgram.empty();
        if (!isCompute && (sources.VertexProgram.empty() || sources.FragmentProgram.empty()))
        {
            VP_CORE_ERROR("Failed to parse shader file: {}", m_shaderPath);
            return 0;
        }
        
        // Compile and link
        const unsigned int program = isCompute
            ? CreateComputeShader(sources.ComputeProgram)
            : CreateShader(sources.VertexProgram, sources.FragmentProgram);
        if (program == 0)
        {
            // The compiler knows only numbers: 2(161) is line 161 of file 2
            VP_CORE_ERROR("Failed to compile/link shader: {}", m_shaderPath);
            for (size_t i = 0; i < sources.Files.size(); i++)
                VP_CORE_ERROR("  File {}: {}", i, sources.Files[i]);
            return 0;
        }
        
        ErrorHandling::SetLabel(GL_PROGRAM, program, m_shaderPath);
        s_BuildCount++;
        return program;
    }

    void Shader::Reload()
    {
        const unsigned int program = Build();
        m_IsBroken = program == 0;
        if (m_IsBroken)
        {
            VP_CORE_WARN("{} keeps its old version", m_shaderPath);
            return;
        }

        glDeleteProgram(m_program);
        m_program = program;

        // The new program can have other locations
        Bind();
        for (auto& [name, uniform] : m_Uniforms)
        {
            uniform.Location = GetUniformLocation(name);
            Upload(uniform);
        }
        VP_CORE_INFO("Reloaded {}", m_shaderPath);
    }

    void Shader::ReloadChanged()
    {
        for (Shader* shader : s_Shaders)
        {
            if (shader->m_program != 0 && shader->m_Watch.HasChanged())
                shader->Reload();
        }
    }

    std::set<std::string> Shader::GetBrokenFiles()
    {
        std::set<std::string> files;
        for (const Shader* shader : s_Shaders)
        {
            if (shader->m_IsBroken) files.insert(shader->m_shaderPath);
        }
        return files;
    }

    int Shader::GetBuildCount()
    {
        return s_BuildCount;
    }

    Shader::~Shader()
    {
        std::erase(s_Shaders, this);
        if (m_program != 0)
        {
            glDeleteProgram(m_program);
            VP_CORE_TRACE("Shader deleted: {}", m_shaderPath);
        }
    }

    Shader::Shader(Shader&& other) noexcept
        : m_shaderPath(std::move(other.m_shaderPath))
        , m_program(other.m_program)
        , m_Uniforms(std::move(other.m_Uniforms))
        , m_Watch(std::move(other.m_Watch))
        , m_IsBroken(other.m_IsBroken)
    {
        other.m_program = 0;
        other.m_IsBroken = false;
        s_Shaders.push_back(this);
    }

    Shader& Shader::operator=(Shader&& other) noexcept
    {
        if (this != &other)
        {
            if (m_program != 0)
                glDeleteProgram(m_program);

            m_shaderPath = std::move(other.m_shaderPath);
            m_program = other.m_program;
            m_Uniforms = std::move(other.m_Uniforms);
            m_Watch = std::move(other.m_Watch);
            m_IsBroken = other.m_IsBroken;
            other.m_program = 0;
            other.m_IsBroken = false;
        }
        return *this;
    }

    void Shader::Bind() const { glUseProgram(m_program); }
    void Shader::Unbind() const { glUseProgram(0); }

    ShaderPrograms Shader::ShaderParser(const std::string& shaderFile)
    {
        const std::filesystem::path filePath = Paths::Resolve(shaderFile);  // Chapter 55
        m_Watch.Add(filePath);
        const std::optional<std::string> text = Files::Read(filePath);
        if (!text)
        {
            VP_CORE_ERROR("Failed to open shader: {} ({})", shaderFile, Paths::ToUtf8(filePath));
            return {};
        }

        enum class ShaderType { None = -1, Vertex = 0, Fragment = 1, Compute = 2 };
        ShaderType type = ShaderType::None;

        std::istringstream file(*text);
        std::stringstream ss[3];
        std::string line;
        int lineNumber = 0;
        std::vector<std::string> files = { shaderFile };

        while (std::getline(file, line))
        {
            lineNumber++;
            if (line.find("#shader") != std::string::npos)
            {
                if (line.find("vertex") != std::string::npos)
                    type = ShaderType::Vertex;
                else if (line.find("fragment") != std::string::npos)
                    type = ShaderType::Fragment;
                else if (line.find("compute") != std::string::npos)
                    type = ShaderType::Compute;
            }
            else if (line.rfind("#include", 0) == 0)
            {
                // Chapter 47: #include "file", relative to this file. Not nested.
                // Chapter 55: or with resources/ or assets/, so that a project can include files of the engine
                const size_t open = line.find('"');
                const size_t close = line.rfind('"');
                const std::string name = (open < close) ? line.substr(open + 1, close - open - 1) : "";
                const size_t slash = shaderFile.find_last_of("/\\");
                const std::string folder = slash == std::string::npos ? "" : shaderFile.substr(0, slash + 1);
                const std::string path = Paths::HasRoot(name) ? name : folder + name;

                const std::filesystem::path includedPath = Paths::Resolve(path);
                m_Watch.Add(includedPath);  // Also if it is missing: it can still appear
                const std::optional<std::string> included = Files::Read(includedPath);
                if (name.empty() || !included)
                {
                    VP_CORE_ERROR("Failed to open '{}', included by {}", path, shaderFile);
                    return {};
                }
                if (type != ShaderType::None)
                {
                    // #line tells the compiler the line and the file of what follows (Chapter 57)
                    ss[int(type)] << "#line 1 " << files.size() << '\n';
                    ss[int(type)] << *included << '\n';
                    ss[int(type)] << "#line " << lineNumber + 1 << " 0\n";
                    files.push_back(path);
                }
            }
            else if (type != ShaderType::None)
            {
                ss[int(type)] << line << '\n';
                if (line.rfind("#version", 0) == 0)  // Nothing may come before #version
                    ss[int(type)] << "#line " << lineNumber + 1 << " 0\n";
            }
        }

        return { ss[0].str(), ss[1].str(), ss[2].str(), files };
    }

    unsigned int Shader::CompileShader(unsigned int type, const std::string& source)
    {
        unsigned int shader = glCreateShader(type);
        const char* src = source.c_str();
        glShaderSource(shader, 1, &src, nullptr);
        glCompileShader(shader);
        return shader;  // CreateShader checks for errors
    }

    unsigned int Shader::CreateShader(const std::string& vert, const std::string& frag)
    {
        unsigned int program = glCreateProgram();

        unsigned int vs = CompileShader(GL_VERTEX_SHADER, vert);
        if (!CheckCompileErrors(vs, "VERTEX"))
        {
            glDeleteShader(vs);
            glDeleteProgram(program);
            return 0;
        }

        unsigned int fs = CompileShader(GL_FRAGMENT_SHADER, frag);
        if (!CheckCompileErrors(fs, "FRAGMENT"))
        {
            glDeleteShader(vs);
            glDeleteShader(fs);
            glDeleteProgram(program);
            return 0;
        }

        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);

        // Cleanup shader objects (attached to program, no longer needed)
        glDeleteShader(vs);
        glDeleteShader(fs);

        if (!CheckCompileErrors(program, "PROGRAM"))
        {
            glDeleteProgram(program);
            return 0;
        }

        return program;
    }

    unsigned int Shader::CreateComputeShader(const std::string& comp)
    {
        unsigned int cs = CompileShader(GL_COMPUTE_SHADER, comp);
        if (!CheckCompileErrors(cs, "COMPUTE"))
        {
            glDeleteShader(cs);
            return 0;
        }

        unsigned int program = glCreateProgram();
        glAttachShader(program, cs);
        glLinkProgram(program);
        glDeleteShader(cs);

        if (!CheckCompileErrors(program, "PROGRAM"))
        {
            glDeleteProgram(program);
            return 0;
        }

        return program;
    }

    int Shader::GetUniformLocation(const std::string& name)
    {
        const int location = glGetUniformLocation(m_program, name.c_str());
        if (location == -1)
            VP_CORE_WARN("Uniform '{}' not found", name);
        return location;
    }

    // Returns true on success, false on error
    bool Shader::CheckCompileErrors(unsigned int shader, std::string type)
    {
        int success;
        char infoLog[1024];
        if (type != "PROGRAM")
        {
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success)
            {
                glGetShaderInfoLog(shader, 1024, NULL, infoLog);
                VP_CORE_ERROR("{} Shader Error:\n{}", type, infoLog);
                return false;
            }
        }
        else
        {
            glGetProgramiv(shader, GL_LINK_STATUS, &success);
            if (!success)
            {
                glGetProgramInfoLog(shader, 1024, NULL, infoLog);
                VP_CORE_ERROR("Shader Linking Error:\n{}", infoLog);
                return false;
            }
        }
        return true;
    }

    void Shader::Set(const std::string& name, const decltype(Uniform::Value)& value)
    {
        // Ask OpenGL for the location only once
        const auto [entry, isNew] = m_Uniforms.try_emplace(name);
        Uniform& uniform = entry->second;
        if (isNew)
            uniform.Location = GetUniformLocation(name);

        uniform.Value = value;
        Upload(uniform);
    }

    void Shader::Upload(const Uniform& uniform)
    {
        // std::visit() calls the function with the type that is in the variant (Chapter 42)
        std::visit([location = uniform.Location](const auto& value)
        {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, int>) glUniform1i(location, value);
            else if constexpr (std::is_same_v<T, float>) glUniform1f(location, value);
            else if constexpr (std::is_same_v<T, glm::vec2>) glUniform2fv(location, 1, &value[0]);
            else if constexpr (std::is_same_v<T, glm::vec3>) glUniform3fv(location, 1, &value[0]);
            else if constexpr (std::is_same_v<T, glm::vec4>) glUniform4fv(location, 1, &value[0]);
            else if constexpr (std::is_same_v<T, glm::mat3>) glUniformMatrix3fv(location, 1, GL_FALSE, &value[0][0]);
            else glUniformMatrix4fv(location, 1, GL_FALSE, &value[0][0]);
        }, uniform.Value);
    }

    void Shader::SetBool(const std::string& name, bool value)
    {
        Set(name, static_cast<int>(value));
    }

    void Shader::SetInt(const std::string& name, int value)
    {
        Set(name, value);
    }

    void Shader::SetFloat(const std::string& name, float value)
    {
        Set(name, value);
    }

    void Shader::SetVec2(const std::string& name, const glm::vec2& value)
    {
        Set(name, value);
    }

    void Shader::SetVec3(const std::string& name, const glm::vec3& value)
    {
        Set(name, value);
    }

    void Shader::SetVec4(const std::string& name, const glm::vec4& value)
    {
        Set(name, value);
    }

    void Shader::SetMatrix3fv(const std::string& name, const glm::mat3& matrix)
    {
        Set(name, matrix);
    }

    void Shader::SetMatrix4fv(const std::string& name, const glm::mat4& matrix)
    {
        Set(name, matrix);
    }

}  // namespace VizEngine
