// VizEngine/src/VizEngine/Renderer/PostProcessPipeline.cpp

#include "PostProcessPipeline.h"
#include "Bloom.h"
#include "VizEngine/Core/Components.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/Texture3D.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/GPUTimer.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <algorithm>
#include <exception>

namespace VizEngine
{
	PostProcessPipeline::~PostProcessPipeline() = default;

	PostProcessPipeline::PostProcessPipeline(int width, int height)
		: m_Width(width), m_Height(height)
	{
		// Create Bloom processor (half resolution, clamped to at least 1)
		int bloomWidth = std::max(width / 2, 1);
		int bloomHeight = std::max(height / 2, 1);
		m_Bloom = std::make_unique<Bloom>(bloomWidth, bloomHeight);

		if (!m_Bloom || !m_Bloom->IsValid())
		{
			VP_CORE_ERROR("PostProcessPipeline: Failed to create Bloom processor!");
		}

		// Load tone mapping shader (the Shader constructor throws on failure)
		try
		{
			m_ToneMappingShader = std::make_shared<Shader>("resources/shaders/tonemapping.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("PostProcessPipeline: Failed to load tone mapping shader: {}", e.what());
			m_IsValid = false;
			return;
		}

		// Create fullscreen quad
		m_FullscreenQuad = std::make_shared<FullscreenQuad>();

		// Create neutral color grading LUT
		m_ColorGradingLUT = Texture3D::CreateNeutralLUT(16);
		if (!m_ColorGradingLUT)
		{
			VP_CORE_WARN("PostProcessPipeline: Failed to create color grading LUT");
		}

		m_IsValid = true;
		VP_CORE_INFO("PostProcessPipeline created: {}x{}", width, height);
	}

	void PostProcessPipeline::Process(std::shared_ptr<Texture> hdrColorTexture,
	                                  const PostProcessing& look,
	                                  Renderer& renderer,
	                                  int windowWidth, int windowHeight,
	                                  const ScreenRegion* region, GPUTimer* timer)
	{
		if (!m_IsValid || !hdrColorTexture) return;

		// Pass 1: Bloom processing
		std::shared_ptr<Texture> bloomTexture = nullptr;
		if (m_EnableBloom && look.BloomIntensity > 0.0f && m_Bloom && m_Bloom->IsValid())
		{
			m_Bloom->SetThreshold(look.BloomThreshold);
			m_Bloom->SetKnee(look.BloomKnee);
			// A file can contain any number, and each pass costs time (Chapter 58b)
			m_Bloom->SetBlurPasses(std::clamp(look.BloomBlurPasses, 1, 10));

			GPUTimer::Scope scope(timer, "Bloom");  // Chapter 50
			bloomTexture = m_Bloom->Process(hdrColorTexture);
		}

		// Pass 2: Tone mapping + compositing to screen
		GPUTimer::Scope scope(timer, "Tone mapping");  // Chapter 50

		// Not earlier: the scissor test would also cut the framebuffers of the bloom
		if (region)
			renderer.EnableScissorTest(region->X, 0, region->Width, windowHeight);

		renderer.SetViewport(0, 0, windowWidth, windowHeight);
		float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		renderer.Clear(clearColor);
		renderer.DisableDepthTest();

		m_ToneMappingShader->Bind();

		// Bind HDR texture
		hdrColorTexture->Bind(TextureSlots::HDRBuffer);
		m_ToneMappingShader->SetInt("u_HDRBuffer", TextureSlots::HDRBuffer);

		// Tone mapping parameters
		m_ToneMappingShader->SetInt("u_ToneMappingMode", look.ToneMapping);
		m_ToneMappingShader->SetFloat("u_Exposure", look.Exposure);
		m_ToneMappingShader->SetFloat("u_Gamma", m_Gamma);
		m_ToneMappingShader->SetFloat("u_WhitePoint", look.WhitePoint);

		// Bloom (only enable when the texture is actually available)
		bool enableBloom = bloomTexture != nullptr;
		m_ToneMappingShader->SetBool("u_EnableBloom", enableBloom);
		m_ToneMappingShader->SetFloat("u_BloomIntensity", look.BloomIntensity);
		if (enableBloom)
		{
			bloomTexture->Bind(TextureSlots::BloomTexture);
			m_ToneMappingShader->SetInt("u_BloomTexture", TextureSlots::BloomTexture);
		}

		// Color grading (only enable when the LUT is actually available)
		bool enableColorGrading = look.ColorGrading && m_ColorGradingLUT;
		m_ToneMappingShader->SetBool("u_EnableColorGrading", enableColorGrading);
		m_ToneMappingShader->SetFloat("u_LUTContribution", look.LUTContribution);
		m_ToneMappingShader->SetFloat("u_Saturation", look.Saturation);
		m_ToneMappingShader->SetFloat("u_Contrast", look.Contrast);
		m_ToneMappingShader->SetFloat("u_Brightness", look.Brightness);

		if (enableColorGrading)
		{
			m_ColorGradingLUT->Bind(TextureSlots::ColorGradingLUT);
			m_ToneMappingShader->SetInt("u_ColorGradingLUT", TextureSlots::ColorGradingLUT);
		}

		m_FullscreenQuad->Render();

		if (region)
			renderer.DisableScissorTest();

		renderer.EnableDepthTest();
	}

	void PostProcessPipeline::SetColorGradingLUT(std::unique_ptr<Texture3D> lut)
	{
		if (lut)
			m_ColorGradingLUT = std::move(lut);
	}

	void PostProcessPipeline::OnResize(int width, int height)
	{
		m_Width = width;
		m_Height = height;

		// Recreate Bloom at half resolution (clamped to at least 1)
		if (m_Bloom)
		{
			auto oldBloom = std::move(m_Bloom);
			m_Bloom = std::make_unique<Bloom>(std::max(width / 2, 1), std::max(height / 2, 1));

			if (!m_Bloom->IsValid())
			{
				VP_CORE_ERROR("PostProcessPipeline: Failed to recreate Bloom on resize, restoring old");
				m_Bloom = std::move(oldBloom);
			}
		}
	}
}
