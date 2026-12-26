// VizEngine/src/VizEngine/Renderer/DepthNormalPrepass.h
// Chapter 45: Writes depth and world-space normals of opaque objects before the main pass.
// Chapter 62: Draws only the objects that it gets, instead of the whole scene.
// Chapter 65: Can leave out normal maps.

#pragma once

#include "VizEngine/Core.h"
#include "RenderPassData.h"
#include <entt/entity/entity.hpp>
#include <memory>
#include <vector>

namespace VizEngine
{
	/**
	 * Draws all opaque and instanced objects into a depth and a normal texture.
	 *
	 * The depth texture is not our own: it is the one of the HDR framebuffer. The main pass then
	 * starts with finished depth, and the GPU rejects hidden fragments before shading them (early-Z).
	 */
	class VizEngine_API DepthNormalPrepass
	{
	public:
		/**
		 * @param width Framebuffer width
		 * @param height Framebuffer height
		 * @param depthTexture Depth-stencil texture shared with the main pass (same size)
		 */
		DepthNormalPrepass(int width, int height, std::shared_ptr<Texture> depthTexture);
		~DepthNormalPrepass() = default;

		/**
		 * Render the scene from the camera. Clears depth, stencil and normals first.
		 * @param objects The objects in the view, all with a mesh (Chapter 62)
		 * @param drawInstanced False when the main pass does not draw instanced objects
		 * @param useNormalMaps As in the main pass (Chapter 65)
		 * @return Depth and normal textures. Normals are in world space, alpha is 0 for the background
		 */
		PrepassOutput Process(Scene& scene, const std::vector<entt::entity>& objects, Camera& camera,
			Renderer& renderer, bool drawInstanced = true, bool useNormalMaps = true);

		/**
		 * Recreate the size-dependent resources.
		 * @param depthTexture The new shared depth-stencil texture
		 */
		void OnResize(int width, int height, std::shared_ptr<Texture> depthTexture);

		bool IsValid() const { return m_IsValid; }
		std::shared_ptr<Texture> GetNormalTexture() const { return m_NormalTexture; }

	private:
		bool CreateFramebuffer(int width, int height, std::shared_ptr<Texture> depthTexture);

		std::shared_ptr<Framebuffer> m_Framebuffer;
		std::shared_ptr<Texture> m_DepthTexture;   // Shared with the HDR framebuffer
		std::shared_ptr<Texture> m_NormalTexture;
		std::shared_ptr<Shader> m_Shader;
		std::shared_ptr<Shader> m_InstancedShader;

		bool m_IsValid = false;
	};
}
