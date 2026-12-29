// VizEngine/src/VizEngine/Renderer/GridPass.h
// Chapter 71b: Viewport Helpers — an endless grid on the ground.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <memory>

namespace VizEngine
{
	class Camera;
	class FullscreenQuad;
	class Renderer;
	class Shader;
	struct RenderView;

	struct GridLook
	{
		glm::vec3 Color = glm::vec3(0.75f);
		float Opacity = 0.6f;
		float Step = 1.0f;        // Meters between two lines. From far away, only every tenth line stays
		int LinesPerStep = 10;    // Until the next stronger line
		float Height = 0.0f;
		float Distance = 100.0f;  // Where it ends. Further away, if the camera is high above it
	};

	/**
	 * Has no lines at all. For each pixel, the shader calculates which point of the ground is there,
	 * and how far it is from the next line.
	 */
	class VizEngine_API GridPass
	{
	public:
		GridPass();

		/** Draw RenderView::Grid into the framebuffer that is bound. */
		void Render(const RenderView& view, const Camera& camera, Renderer& renderer, FullscreenQuad& quad);

	private:
		std::shared_ptr<Shader> m_Shader;
	};
}
