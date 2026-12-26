// VizEngine/src/VizEngine/Renderer/PostProcessPipeline.h
// Chapter 43: Composes Bloom + Tone Mapping + Color Grading (extracted from SandboxApp).
// Chapter 50: Can write to a part of the window only, and measures its passes.
// Chapter 58b: The look comes from the scene. Only what belongs to the user or the program stays here.

#pragma once

#include "VizEngine/Core.h"
#include <memory>

namespace VizEngine
{
	class Texture;
	class Texture3D;
	class Shader;
	class Bloom;
	class FullscreenQuad;
	class Renderer;
	class GPUTimer;
	struct PostProcessing;

	/**
	 * A part of the window, from its bottom to its top (Chapter 50).
	 */
	struct ScreenRegion
	{
		int X = 0;
		int Width = 0;
	};

	/**
	 * Post-processing pipeline: Bloom -> Tone Mapping -> Color Grading.
	 * Reads an HDR color texture and renders the final LDR result to the screen.
	 */
	class VizEngine_API PostProcessPipeline
	{
	public:
		PostProcessPipeline(int width, int height);
		~PostProcessPipeline();

		/**
		 * Process the HDR buffer and render to the default framebuffer (screen).
		 * @param hdrColorTexture The HDR scene color texture
		 * @param look Exposure, bloom and colors, from the scene (Chapter 58b)
		 * @param renderer The renderer for state management
		 * @param windowWidth Window width for viewport
		 * @param windowHeight Window height for viewport
		 * @param region The part of the window to write, or null for all of it (Chapter 50)
		 * @param timer Measures bloom and tone mapping, may be null (Chapter 50)
		 */
		void Process(std::shared_ptr<Texture> hdrColorTexture, const PostProcessing& look, Renderer& renderer,
		             int windowWidth, int windowHeight,
		             const ScreenRegion* region = nullptr, GPUTimer* timer = nullptr);

		/**
		 * Recreate internal resources on resize.
		 */
		void OnResize(int width, int height);

		bool IsValid() const { return m_IsValid; }

		// The user can switch bloom off, but only the scene says how strong it is (Chapter 58b)
		void SetEnableBloom(bool enable) { m_EnableBloom = enable; }
		bool GetEnableBloom() const { return m_EnableBloom; }

		// Depends on the display
		void SetGamma(float gamma) { m_Gamma = gamma; }
		float GetGamma() const { return m_Gamma; }

		/**
		 * Replace the neutral LUT. Null is ignored.
		 */
		void SetColorGradingLUT(std::unique_ptr<Texture3D> lut);

	private:
		// Bloom processor
		std::unique_ptr<Bloom> m_Bloom;

		// Tone mapping
		std::shared_ptr<Shader> m_ToneMappingShader;
		std::shared_ptr<FullscreenQuad> m_FullscreenQuad;

		// Color grading
		std::unique_ptr<Texture3D> m_ColorGradingLUT;

		bool m_EnableBloom = true;
		float m_Gamma = 2.2f;

		int m_Width, m_Height;
		bool m_IsValid = false;
	};
}
