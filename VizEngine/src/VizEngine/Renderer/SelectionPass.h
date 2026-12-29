// VizEngine/src/VizEngine/Renderer/SelectionPass.h
// Chapter 71: Selecting in the Viewport — finds the entities below the mouse, and draws a line around the selected ones.
// Chapter 71b: Viewport Helpers — icons have numbers too.
// Chapter 71c: Hiding and Locking — no outline for what is hidden, no answer for what is locked.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <entt/entity/entity.hpp>
#include <memory>
#include <optional>
#include <vector>

namespace VizEngine
{
	class Camera;
	class Framebuffer;
	class FullscreenQuad;
	class IconPass;
	class Renderer;
	class Scene;
	class Shader;
	class ShaderStorageBuffer;
	class Texture;
	struct RenderView;

	/** Which pixels of a picture. As in OpenGL, y = 0 is at the bottom. */
	struct PickArea
	{
		int X = 0;
		int Y = 0;
		int Width = 1;
		int Height = 1;
		// Everything at the pixel X, Y, also what is behind something else
		bool All = false;
	};

	struct PickAnswer
	{
		PickArea Area;
		// One for each pixel, line by line. With PickArea::All, each entity once, the closest first.
		// entt::null where nothing is. An entity can be gone since then
		std::vector<entt::entity> Entities;
	};

	/** What a view needs for this pass (Chapter 67). */
	struct PickTargets
	{
		std::shared_ptr<Texture> Numbers;
		std::shared_ptr<Texture> Depth;
		std::shared_ptr<Framebuffer> Target;
		std::shared_ptr<ShaderStorageBuffer> Buffer;  // The answer, on its way to us
		std::optional<PickArea> Waiting;

		bool Prepare(int width, int height);
	};

	struct OutlineLook
	{
		glm::vec4 Main = glm::vec4(1.0f, 0.6f, 0.0f, 1.0f);     // The last one of RenderView::Selected
		glm::vec4 Others = glm::vec4(0.8f, 0.35f, 0.0f, 1.0f);
		glm::vec4 Pointed = glm::vec4(1.0f, 1.0f, 1.0f, 0.7f);  // RenderView::Pointed
		float Width = 2.0f;          // Pixels
		float HiddenOpacity = 0.3f;  // Of the parts behind something else
	};

	/**
	 * Both jobs begin with the same picture: each object is drawn with a number instead of a color.
	 */
	class VizEngine_API SelectionPass
	{
	public:
		OutlineLook Look;

		SelectionPass();

		/** Answer RenderView::Question. RenderView::TakeAnswer() has the answer in the next frame. */
		void Pick(RenderView& view, const Scene& scene, const Camera& camera, Renderer& renderer, IconPass& icons);

		/** Mark the pixels of the selected entities. False if there are none. */
		bool Mark(RenderView& view, const Scene& scene, const Camera& camera, Renderer& renderer, IconPass& icons);

		/** After Mark(): draw the line into the framebuffer that is bound. */
		void DrawOutline(const RenderView& view, Renderer& renderer, FullscreenQuad& quad);

		bool IsValid() const { return m_Shader && m_InstancedShader && m_OutlineShader; }

	private:
		void Begin(const Camera& camera, bool listAll);
		void Draw(const Scene& scene, entt::entity entity, uint32_t number, Renderer& renderer);
		void DrawBranch(const RenderView& view, const Scene& scene, entt::entity entity, uint32_t number, Renderer& renderer);

		std::shared_ptr<Shader> m_Shader;
		std::shared_ptr<Shader> m_InstancedShader;
		std::shared_ptr<Shader> m_OutlineShader;
	};
}
