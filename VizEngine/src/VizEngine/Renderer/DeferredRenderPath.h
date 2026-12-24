// VizEngine/src/VizEngine/Renderer/DeferredRenderPath.h
// Chapter 47: Deferred rendering. Materials go into a G-buffer, lighting happens in screen space.
// Chapter 48: SSAO between the geometry pass and the lighting pass.
// Chapter 49: SSR at the same place.
// Chapter 50: The debug UI draws into the window of the caller.

#pragma once

#include "ForwardPlusRenderPath.h"
#include <memory>

namespace VizEngine
{
	/**
	 * Deferred rendering path.
	 *
	 *   1. Geometry pass: every opaque object writes its material, normal and depth, no lighting
	 *   2. Light culling: the tiles of Forward+, with the depth of the G-buffer
	 *   3. Lighting pass: one fullscreen quad lights each pixel once
	 *   4. Forward pass: instanced objects, and later the transparent ones
	 *
	 * It extends ForwardPlusRenderPath because steps 2 and 4 are the ones from there.
	 */
	class VizEngine_API DeferredRenderPath : public ForwardPlusRenderPath
	{
	public:
		DeferredRenderPath();
		~DeferredRenderPath() override;

		void OnAttach(int width, int height) override;
		void OnDetach() override;
		void Execute(const RenderPassData& data) override;
		bool NeedsDepthPrepass() const override { return false; }
		bool ProvidesGBufferDepth() const override { return true; }
		bool ProvidesGBufferNormals() const override { return true; }
		std::shared_ptr<Texture> GetDepthTexture() const override { return m_DepthTexture; }
		std::shared_ptr<Texture> GetNormalTexture() const override { return m_NormalTexture; }
		void OnImGuiDebug() override;
		const char* GetName() const override { return "Deferred"; }
		RenderPathType GetType() const override { return RenderPathType::Deferred; }

	private:
		/**
		 * (Re)create both framebuffers when the target textures have changed, e.g. after a resize.
		 */
		bool UpdateFramebuffers(const RenderPassData& data);

		void GeometryPass(const RenderPassData& data);
		void LightingPass(const RenderPassData& data);

		std::unique_ptr<Shader> m_GeometryShader;
		std::unique_ptr<Shader> m_GeometryInstancedShader;
		std::unique_ptr<Shader> m_LightingShader;

		// G-buffer
		std::unique_ptr<Framebuffer> m_GBuffer;
		std::shared_ptr<Texture> m_AlbedoTexture;
		std::shared_ptr<Texture> m_NormalTexture;     // Same format as in the prepass (Chapter 45)
		std::shared_ptr<Texture> m_MaterialTexture;   // Roughness, AO, metallic, and whether to light the pixel
		std::shared_ptr<Texture> m_EmissiveTexture;   // Linear, can be brighter than 1
		std::shared_ptr<Texture> m_DepthTexture;      // Shared with the HDR framebuffer

		// HDR color without depth: the lighting pass reads the depth texture, so it must not be attached
		std::unique_ptr<Framebuffer> m_LightingFramebuffer;
		std::shared_ptr<Texture> m_TargetColor;
	};
}
