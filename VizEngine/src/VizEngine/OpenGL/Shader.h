// VizEngine/src/VizEngine/OpenGL/Shader.h
// Chapter 10: Shader and Renderer — GLSL shader loader, compiler, and uniform setter.
// Chapter 37: PBR Implementation — SetMatrix3fv added for u_NormalMatrix upload.
// Chapter 46: Forward+ Rendering — compute shaders (#shader compute).
// Chapter 47: Deferred Rendering — #include "file" pastes a shared GLSL file.

#pragma once

#include <glad/glad.h>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <unordered_map>
#include "glm.hpp"
#include "VizEngine/Core.h"

namespace VizEngine
{
	// Sources from one .shader file: either vertex and fragment, or compute alone (Chapter 46).
	struct ShaderPrograms
	{
		std::string VertexProgram;
		std::string FragmentProgram;
		std::string ComputeProgram;
	};

	// Shader Class
	class VizEngine_API Shader
	{
	public:
		// Constructor that build the Shader Program
		Shader(const std::string& shaderFile);
		// Destructor
		~Shader();

		// Prevent copying (Rule of 5)
		Shader(const Shader&) = delete;
		Shader& operator=(const Shader&) = delete;

		// Allow moving
		Shader(Shader&& other) noexcept;
		Shader& operator=(Shader&& other) noexcept;

		// Binds the Shader Program
		void Bind() const;
		// Unbinds the Shader Program
		void Unbind() const;

		// Validation
		bool IsValid() const { return m_program != 0; }

		// Utility uniform functions
		void SetBool(const std::string& name, bool value);
		void SetInt(const std::string& name, int value);
		void SetFloat(const std::string& name, float value);
		void SetVec3(const std::string& name, const glm::vec3& value);
		void SetVec4(const std::string& name, const glm::vec4& value);
		void SetColor(const std::string& name, const glm::vec4& value);
		void SetMatrix4fv(const std::string& name, const glm::mat4& matrix);
		void SetMatrix3fv(const std::string& name, const glm::mat3& matrix);
		void SetVec2(const std::string& name, const glm::vec2& value);

	private:
		std::string m_shaderPath;
		unsigned int m_program;
		std::unordered_map<std::string, int> m_LocationCache;

		// Shader parser with a return type of ShaderPrograms
		ShaderPrograms ShaderParser(const std::string& shaderFile);
		// Shader compiler
		unsigned int CompileShader(unsigned int type, const std::string& source);
		// Creates the final shader 
		unsigned int CreateShader(const std::string& vert, const std::string& frag);
		// Creates a program with a single compute stage (Chapter 46)
		unsigned int CreateComputeShader(const std::string& comp);
		// Get uniform location for the set shader uniforms
		int GetUniformLocation(const std::string& name);
		// Utility function for checking shader compilation/linking errors.
		// Returns true on success, false on error.
		bool CheckCompileErrors(unsigned int shader, std::string type);
	};
}