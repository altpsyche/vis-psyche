// VizEngine/src/VizEngine/Renderer/DepthNormalPrepass.h
// Chapter 45: Writes depth and world-space normals of opaque objects before the main pass.
// Chapter 62: Draws only the objects that it gets, instead of the whole scene.
// Chapter 65: Can leave out normal maps.
// Chapter 67: Draws into the textures of a view.
// Chapter 71c: Gets a list of the instanced objects too.

#pragma once

#include "VizEngine/Core.h"
#include "RenderPassData.h"
#include <entt/entity/entity.hpp>
#include <memory>
#include <vector>

namespace VizEngine
{
	/**
	 * What each view has of its own (Chapter 67).
	 */
	struct VizEngine_API PrepassTargets
	{
		std::shared_ptr<Texture> Normals;
		std::shared_ptr<Texture> Depth;  // Shared with the HDR framebuffer
		std::shared_ptr<Framebuffer> Target;
		bool IsComplete = false;

		// Makes the normals, if they do not belong to this depth texture yet
		void Follow(const std::shared_ptr<Texture>& depth);
	};

	/**
	 * Draws all opaque and instanced objects into a depth and a normal texture.
	 *
	 * The depth texture is not our own: it is the one of the HDR framebuffer. The main pass then
	 * starts with finished depth, and the GPU rejects hidden fragments before shading them (early-Z).
	 */
	class VizEngine_API DepthNormalPrepass
	{
	public:
		DepthNormalPrepass();
		~DepthNormalPrepass() = default;

		/**
		 * Render the scene from the camera. Clears depth, stencil and normals first.
		 * @param targets Of the view (Chapter 67)
		 * @param depth Depth-stencil texture shared with the main pass (Chapter 67)
		 * @param objects The objects in the view, all with a mesh (Chapter 62)
		 * @param instances The instanced objects in the view. Empty when the main pass does not draw them (Chapter 71c)
		 * @param useNormalMaps As in the main pass (Chapter 65)
		 * @return Depth and normal textures. Normals are in world space, alpha is 0 for the background
		 */
		PrepassOutput Process(PrepassTargets& targets, const std::shared_ptr<Texture>& depth,
			Scene& scene, const std::vector<entt::entity>& objects, const std::vector<entt::entity>& instances,
			Camera& camera, Renderer& renderer, bool useNormalMaps = true);

		bool IsValid() const { return m_IsValid; }

	private:
		std::shared_ptr<Shader> m_Shader;
		std::shared_ptr<Shader> m_InstancedShader;

		bool m_IsValid = false;
	};
}
