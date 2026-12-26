// VizEngine/src/VizEngine/Renderer/ShadowPass.h
// Chapter 43: Encapsulates shadow map generation (extracted from SandboxApp).
// Chapter 55b: The resolution can change at runtime.
// Chapter 61: Keeps its last result, so that debug drawing can show the box of the shadow map.
// Chapter 62: Draws only the objects that it gets, instead of the whole scene.

#pragma once

#include "VizEngine/Core.h"
#include "RenderPassData.h"
#include <entt/entity/entity.hpp>
#include <memory>
#include <vector>

namespace VizEngine
{
	class Framebuffer;
	class Texture;
	class Shader;
	class Scene;
	class Renderer;
	struct DirectionalLight;

	/**
	 * Generates a shadow map from a directional light's perspective.
	 * Produces a ShadowData struct containing the depth texture and light-space matrix.
	 */
	class VizEngine_API ShadowPass
	{
	public:
		/**
		 * Create a shadow mapping pass.
		 * @param resolution Shadow map resolution (e.g., 2048)
		 */
		ShadowPass(int resolution = 2048);
		~ShadowPass() = default;

		/**
		 * Render the scene from the light's perspective to generate shadow map.
		 * @param scene The scene to render
		 * @param casters The objects that can throw a shadow into the map, all with a mesh (Chapter 62)
		 * @param light The directional light to cast shadows from
		 * @param renderer The renderer for draw calls
		 * @param drawInstanced False when instanced objects are not drawn, so they cast no shadow
		 * @return ShadowData with the depth texture and light-space matrix
		 */
		ShadowData Process(Scene& scene, const std::vector<entt::entity>& casters,
		                   const DirectionalLight& light, Renderer& renderer, bool drawInstanced = true);

		/**
		 * What the shadow map of this light will see (Chapter 62).
		 */
		glm::mat4 ComputeLightSpaceMatrix(const DirectionalLight& light) const;

		bool IsValid() const { return m_IsValid; }

		/**
		 * The next call of Process() makes the new shadow map (Chapter 55b).
		 */
		void SetResolution(int resolution) { m_Resolution = resolution; }
		int GetResolution() const { return m_Resolution; }
		std::shared_ptr<Texture> GetShadowMap() const { return m_ShadowMapDepth; }

		/**
		 * What Process() returned last. Not valid before the first shadow map (Chapter 61).
		 */
		const ShadowData& GetLastResult() const { return m_LastResult; }

	private:
		bool CreateShadowMap();

		std::shared_ptr<Framebuffer> m_ShadowMapFramebuffer;
		std::shared_ptr<Texture> m_ShadowMapDepth;
		std::shared_ptr<Shader> m_ShadowDepthShader;
		std::shared_ptr<Shader> m_InstancedShadowDepthShader;  // Chapter 35

		ShadowData m_LastResult;  // Chapter 61
		int m_Resolution;
		bool m_IsValid = false;
	};
}
