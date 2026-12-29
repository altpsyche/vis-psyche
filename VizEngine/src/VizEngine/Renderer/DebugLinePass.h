// VizEngine/src/VizEngine/Renderer/DebugLinePass.h
// Chapter 61: Debug Drawing — draws the lines of DebugDraw on top of the finished picture.
// Chapter 67: Sends the lines to the GPU once, for all views.
// Chapter 71b: Viewport Helpers — also draws the lines that belong to one view.

#pragma once

#include "VizEngine/Core.h"
#include "DebugDraw.h"
#include "VizEngine/OpenGL/IndexBuffer.h"
#include "VizEngine/OpenGL/ShaderStorageBuffer.h"
#include "VizEngine/OpenGL/VertexArray.h"
#include "glm.hpp"
#include <memory>
#include <vector>

namespace VizEngine
{
	class Camera;
	class Renderer;
	class Shader;
	struct RenderView;

	/**
	 * Draws each line as two triangles, so that it has a width in pixels and soft edges.
	 * Runs after the tone mapping, so a color arrives on the screen as it is.
	 */
	class VizEngine_API DebugLinePass
	{
	public:
		DebugLinePass();

		/**
		 * Take the lines of this frame, the shared ones and those of the views (Chapter 71b).
		 * Call it once, before the first picture (Chapter 67).
		 * @param withShared False for a scene that is not the active one (Chapter 72b)
		 */
		void Upload(const std::vector<RenderView*>& views, bool withShared);

		/**
		 * Draw the lines into the framebuffer that is bound. It must have the size of the view.
		 * What is behind the scene is drawn weaker.
		 */
		void Render(const RenderView& view, const Camera& camera, Renderer& renderer);

		void SetWidth(float pixels) { m_Width = glm::clamp(pixels, 1.0f, 10.0f); }
		void SetHiddenOpacity(float opacity) { m_HiddenOpacity = glm::clamp(opacity, 0.0f, 1.0f); }

		float GetWidth() const { return m_Width; }
		float GetHiddenOpacity() const { return m_HiddenOpacity; }

		bool IsValid() const { return m_Shader != nullptr; }

	private:
		void Draw(int first, int count, Renderer& renderer);

		std::shared_ptr<Shader> m_Shader;
		std::vector<DebugLine> m_AllLines;  // The shared ones first
		ShaderStorageBuffer m_Lines;
		int m_SharedCount = 0;
		VertexArray m_VertexArray;  // Empty: the vertex shader reads m_Lines. OpenGL wants one anyway
		IndexBuffer m_Indices;

		float m_Width = 2.0f;
		float m_HiddenOpacity = 0.25f;
	};
}
