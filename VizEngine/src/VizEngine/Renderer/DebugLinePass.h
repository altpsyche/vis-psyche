// VizEngine/src/VizEngine/Renderer/DebugLinePass.h
// Chapter 61: Debug Drawing — draws the lines of DebugDraw on top of the finished picture.
// Chapter 67: Sends the lines to the GPU once, for all views.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/OpenGL/IndexBuffer.h"
#include "VizEngine/OpenGL/ShaderStorageBuffer.h"
#include "VizEngine/OpenGL/VertexArray.h"
#include "glm.hpp"
#include <memory>

namespace VizEngine
{
	class Camera;
	class Renderer;
	class Shader;
	class Texture;

	/**
	 * Draws each line as two triangles, so that it has a width in pixels and soft edges.
	 * Runs after the tone mapping, so a color arrives on the screen as it is.
	 */
	class VizEngine_API DebugLinePass
	{
	public:
		DebugLinePass();

		/**
		 * Take the lines of this frame. Call it once, before the first picture (Chapter 67).
		 */
		void Upload();

		/**
		 * Draw the lines into the framebuffer that is bound. It must have the size of the depth texture.
		 * @param depth Depth of the scene. What is behind it is drawn weaker
		 */
		void Render(const Camera& camera, Renderer& renderer, const Texture& depth);

		void SetWidth(float pixels) { m_Width = glm::clamp(pixels, 1.0f, 10.0f); }
		void SetHiddenOpacity(float opacity) { m_HiddenOpacity = glm::clamp(opacity, 0.0f, 1.0f); }

		float GetWidth() const { return m_Width; }
		float GetHiddenOpacity() const { return m_HiddenOpacity; }

		bool IsValid() const { return m_Shader != nullptr; }

	private:
		std::shared_ptr<Shader> m_Shader;
		ShaderStorageBuffer m_Lines;
		int m_LineCount = 0;
		VertexArray m_VertexArray;  // Empty: the vertex shader reads m_Lines. OpenGL wants one anyway
		IndexBuffer m_Indices;

		float m_Width = 2.0f;
		float m_HiddenOpacity = 0.25f;
	};
}
