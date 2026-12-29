// VizEngine/src/VizEngine/Renderer/IconPass.h
// Chapter 71b: Viewport Helpers — icons for what has no triangles.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/OpenGL/IndexBuffer.h"
#include "VizEngine/OpenGL/ShaderStorageBuffer.h"
#include "VizEngine/OpenGL/VertexArray.h"
#include "glm.hpp"
#include <entt/entity/entity.hpp>
#include <memory>
#include <vector>

namespace VizEngine
{
	class Camera;
	class Renderer;
	class Shader;
	class Texture;
	struct RenderView;

	// Must match Icon in icon.glsl. The entity fills the gap that std430 leaves after a vec3
	struct ViewIcon
	{
		glm::vec3 Position;
		entt::entity Entity = entt::null;  // Whom a click on it selects
		glm::vec4 Color;
		glm::vec4 Area;                    // In the image: the corner with the smallest u and v, then the opposite one
	};

	struct IconLook
	{
		// How far each pixel is from the edge of its icon: 0.5 on the edge, more inside.
		// Whoever puts icons into a view supplies it. The first row is the top
		std::shared_ptr<Texture> Image;
		float Size = 32.0f;           // Pixels
		float HiddenOpacity = 0.3f;   // Behind something else
	};

	/**
	 * Draws RenderView::Icons: squares that always face the camera and keep their size on the screen.
	 */
	class VizEngine_API IconPass
	{
	public:
		IconLook Look;

		IconPass();

		/** Take the icons of this frame, once and before the first picture. */
		void Upload(const std::vector<RenderView*>& views);

		/** Draw the icons into the framebuffer that is bound. */
		void Render(const RenderView& view, const Camera& camera, Renderer& renderer);

		/** For SelectionPass: draw one of the icons with a number instead of a color (Chapter 71). */
		void DrawNumber(const RenderView& view, size_t index, uint32_t number, bool listAll, const Camera& camera, Renderer& renderer);

	private:
		bool IsReady(const RenderView& view) const;
		void Begin(Shader& shader, const RenderView& view, const Camera& camera);

		std::shared_ptr<Shader> m_Shader;
		std::shared_ptr<Shader> m_NumberShader;
		std::vector<ViewIcon> m_AllIcons;
		ShaderStorageBuffer m_Icons;
		VertexArray m_VertexArray;  // Empty, as for the lines (Chapter 61)
		IndexBuffer m_Indices;
	};
}
