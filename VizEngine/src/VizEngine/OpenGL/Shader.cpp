#include "Shader.h"
#include "ErrorHandling.h"
#include "VizEngine/Log.h"
#include "VizEngine/Core/Paths.h"
#include <stdexcept>

namespace VizEngine
{
	// Constructor that builds the final Shader
	Shader::Shader(const std::string& shaderFile)
		: m_shaderPath(shaderFile), m_program(0)
	{
		// Parse the shader file
		ShaderPrograms sources = ShaderParser(shaderFile);
		const bool isCompute = !sources.ComputeProgram.empty();
		if (!isCompute && (sources.VertexProgram.empty() || sources.FragmentProgram.empty()))
		{
			VP_CORE_ERROR("Failed to parse shader file: {}", shaderFile);
			throw std::runtime_error("Failed to parse shader: " + shaderFile);
		}
		
		// Compile and link
		m_program = isCompute
			? CreateComputeShader(sources.ComputeProgram)
			: CreateShader(sources.VertexProgram, sources.FragmentProgram);
		if (m_program == 0)
		{
			VP_CORE_ERROR("Failed to compile/link shader: {}", shaderFile);
			throw std::runtime_error("Failed to compile shader: " + shaderFile);
		}
		ErrorHandling::SetLabel(GL_PROGRAM, m_program, shaderFile);
	}

	Shader::~Shader()
	{
		if (m_program != 0)
		{
			glDeleteProgram(m_program);
		}
	}

	// Move constructor
	Shader::Shader(Shader&& other) noexcept
		: m_shaderPath(std::move(other.m_shaderPath)),
		  m_program(other.m_program),
		  m_LocationCache(std::move(other.m_LocationCache))
	{
		other.m_program = 0;
	}

	// Move assignment operator
	Shader& Shader::operator=(Shader&& other) noexcept
	{
		if (this != &other)
		{
			if (m_program != 0)
			{
				glDeleteProgram(m_program);
			}
			m_shaderPath = std::move(other.m_shaderPath);
			m_program = other.m_program;
			m_LocationCache = std::move(other.m_LocationCache);
			other.m_program = 0;
		}
		return *this;
	}

	// Bind the Shader Program
	void Shader::Bind() const
	{
		glUseProgram(m_program);
	}

	// Unbind the Shader Program
	void Shader::Unbind() const
	{
		glUseProgram(0);
	}

	// Reads a .shader file and outputs one string per stage in the Shader Program Struct
	ShaderPrograms Shader::ShaderParser(const std::string& shaderFile)
	{
		const std::filesystem::path filePath = Paths::Resolve(shaderFile);  // Chapter 55
		std::ifstream file(filePath, std::ios::binary);
		if (!file.is_open())
		{
			VP_CORE_ERROR("Failed to open shader file: {} ({})", shaderFile, Paths::ToUtf8(filePath));
			return {};
		}

		enum class ShaderType { None = -1, Vertex = 0, Fragment = 1, Compute = 2 };
		ShaderType type = ShaderType::None;

		std::stringstream ss[3];
		std::string line;

		while (std::getline(file, line))
		{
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

				std::ifstream included(Paths::Resolve(path), std::ios::binary);
				if (name.empty() || !included)
				{
					VP_CORE_ERROR("Failed to open '{}', included by {}", path, shaderFile);
					return {};
				}
				if (type != ShaderType::None)
				{
					ss[int(type)] << included.rdbuf() << '\n';
				}
			}
			else if (type != ShaderType::None)
			{
				ss[int(type)] << line << '\n';
			}
		}

		return { ss[0].str(), ss[1].str(), ss[2].str() };
	}

	// compile and create shaders
	unsigned int Shader::CompileShader(unsigned int type, const std::string& source)
	{
		// Convert the shader source strings into character arrays
		const char* src = source.c_str();

		// Create Vertex Shader Object and get its reference
		unsigned int id = glCreateShader(type);
		// Attach Vertex Shader source to the Vertex Shader Object
		glShaderSource(id, 1, &src, nullptr);
		// Check and Compile the Vertex Shader into machine code
		glCompileShader(id);

		return id;
	}

	unsigned int Shader::CreateShader(const std::string& vert, const std::string& frag)
	{
		// Create Shader Program Object and get its reference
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

		// Attach the Vertex and Fragment Shaders to the Shader Program
		glAttachShader(program, vs);
		glAttachShader(program, fs);
		// Wrap-up/Link all the shaders together into the Shader Program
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
		if (m_LocationCache.find(name) != m_LocationCache.end())
			return m_LocationCache[name];

		int location = glGetUniformLocation(m_program, name.c_str());
		if (location == -1)
			VP_CORE_WARN("Shader Uniform {} doesn't exist!", name);

		m_LocationCache[name] = location;
		return location;
	}

	// utility function for checking shader compilation/linking errors.
	// Returns true on success, false on error.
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

	// utility uniform functions
	void Shader::SetBool(const std::string& name, bool value)
	{
		glUniform1i(GetUniformLocation(name), static_cast<int>(value));
	}

	void Shader::SetInt(const std::string& name, int value)
	{
		glUniform1i(GetUniformLocation(name), value);
	}

	void Shader::SetFloat(const std::string& name, float value)
	{
		glUniform1f(GetUniformLocation(name), value);
	}

	void Shader::SetVec2(const std::string& name, const glm::vec2& value)
	{
		glUniform2f(GetUniformLocation(name), value.x, value.y);
	}

	void Shader::SetVec3(const std::string& name, const glm::vec3& value)
	{
		glUniform3f(GetUniformLocation(name), value.x, value.y, value.z);
	}

	void Shader::SetVec4(const std::string& name, const glm::vec4& value)
	{
		glUniform4f(GetUniformLocation(name), value.x, value.y, value.z, value.w);
	}

	void Shader::SetMatrix4fv(const std::string& name, const glm::mat4& matrix)
	{
		glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, &matrix[0][0]);
	}

	void Shader::SetMatrix3fv(const std::string& name, const glm::mat3& matrix)
	{
		glUniformMatrix3fv(GetUniformLocation(name), 1, GL_FALSE, &matrix[0][0]);
	}
}
