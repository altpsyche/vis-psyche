// VizEngine/src/VizEngine/Renderer/DeferredRenderPath.h
// Chapter 47: Deferred rendering. Materials go into a G-buffer, lighting happens in screen space.
// Chapter 48: SSAO between the geometry pass and the lighting pass.
// Chapter 49: SSR at the same place.
// Chapter 50: The debug UI draws into the window of the caller.
// Chapter 67: The G-buffer belongs to a view.

#pragma once

#include "ForwardPlusRenderPath.h"
#include <memory>

namespace VizEngine
{
	/**
	 * What the geometry pass writes. Each view that is drawn with this path has its own (Chapter 67).
	 */
	struct VizEngine_API GBuffer
	{
		std::shared_ptr<Framebuffer> Target;
		std::shared_ptr<Texture> Albedo;
		std::shared_ptr<Texture> Normals;    // Same format as in the prepass (Chapter 45)
		std::shared_ptr<Texture> Surface;    // Roughness, AO, metallic, and whether to light the pixel
		std::shared_ptr<Texture> Emissive;   // Linear, can be brighter than 1
		std::shared_ptr<Texture> Depth;      // Shared with the HDR framebuffer

		// HDR color without depth: the lighting pass reads the depth texture, so it must not be attached
		std::shared_ptr<Framebuffer> LightingTarget;
		std::shared_ptr<Texture> Color;

		// (Re)creates both framebuffers when the textures of the view have changed, e.g. after a resize
		bool Follow(const std::shared_ptr<Texture>& color, const std::shared_ptr<Texture>& depth);
	};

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

		void OnAttach() override;
		void OnDetach() override;
		void Execute(const RenderPassData& data) override;
		bool NeedsDepthPrepass() const override { return false; }
		bool ProvidesGBufferDepth() const override { return true; }
		void OnImGuiDebug(const RenderView& view) override;
		const char* GetName() const override { return "Deferred"; }

	private:
		void GeometryPass(const RenderPassData& data);
		void LightingPass(const RenderPassData& data);

		std::unique_ptr<Shader> m_GeometryShader;
		std::unique_ptr<Shader> m_GeometryInstancedShader;
		std::unique_ptr<Shader> m_LightingShader;
	};
}
