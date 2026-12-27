// VizEngine/src/VizEngine/Renderer/SSAOEffect.cpp

#include "SSAOEffect.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <cmath>
#include <exception>
#include <string>

namespace VizEngine
{
	SSAOEffect::SSAOEffect()
	{
		try
		{
			m_Shader = std::make_shared<Shader>("resources/shaders/ssao.shader");
			m_BlurShader = std::make_shared<Shader>("resources/shaders/ssao_blur.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("SSAOEffect: Failed to load shaders: {}", e.what());
			return;
		}

		UploadSamples();

		m_IsValid = true;
		VP_CORE_INFO("SSAOEffect created: {} samples", m_SampleCount);
	}

	void SSAOTargets::Resize(int width, int height)
	{
		if (Raw && Raw->GetWidth() == width && Raw->GetHeight() == height) return;

		// One value between 0 and 1 per pixel, so 8 bits in one channel are enough
		Raw = std::make_shared<Texture>(width, height, GL_R8, GL_RED, GL_UNSIGNED_BYTE);
		Blurred = std::make_shared<Texture>(width, height, GL_R8, GL_RED, GL_UNSIGNED_BYTE);

		RawFramebuffer = std::make_shared<Framebuffer>(width, height);
		RawFramebuffer->AttachColorTexture(Raw, 0);
		BlurFramebuffer = std::make_shared<Framebuffer>(width, height);
		BlurFramebuffer->AttachColorTexture(Blurred, 0);
		Raw->SetName("SSAO raw");
		RawFramebuffer->SetName("SSAO raw");
		Blurred->SetName("SSAO blurred");
		BlurFramebuffer->SetName("SSAO blurred");

		IsComplete = RawFramebuffer->IsComplete() && BlurFramebuffer->IsComplete();
		BlurFramebuffer->Unbind();

		if (!IsComplete)
			VP_CORE_ERROR("SSAOEffect: Framebuffers not complete!");
	}

	void SSAOEffect::SetSampleCount(int count)
	{
		count = glm::clamp(count, 1, MaxSamples);
		if (count == m_SampleCount) return;

		m_SampleCount = count;
		if (m_Shader)
			UploadSamples();
	}

	void SSAOEffect::UploadSamples()
	{
		m_Shader->Bind();
		m_Shader->SetInt("u_SampleCount", m_SampleCount);

		for (int i = 0; i < m_SampleCount; ++i)
		{
			// Direction: spread points evenly over a disk in a spiral, then lift them onto the hemisphere.
			// This gives more directions near the normal, where the surface receives more light
			const float u = (i + 0.5f) / static_cast<float>(m_SampleCount);
			const float angle = i * 2.39996f;  // Golden angle
			const float r = std::sqrt(u);
			const glm::vec3 direction(r * std::cos(angle), r * std::sin(angle), std::sqrt(1.0f - u));

			// Length: 1/2, 1/4, 3/4, 1/8, ... (the bits of i mirrored at the point), so that near and
			// far points are mixed over all directions
			float t = 0.0f;
			float digit = 0.5f;
			for (int bits = i + 1; bits > 0; bits /= 2, digit *= 0.5f)
				t += (bits % 2) * digit;

			// Squared: more points close to the pixel, where occluders matter most
			const float length = glm::mix(0.1f, 1.0f, t * t);

			m_Shader->SetVec3("u_Samples[" + std::to_string(i) + "]", direction * length);
		}
	}

	std::shared_ptr<Texture> SSAOEffect::Process(SSAOTargets& targets, const Camera& camera, Renderer& renderer, FullscreenQuad& quad,
		const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals)
	{
		if (!m_IsValid || !depth || !normals) return nullptr;
		targets.Resize(depth->GetWidth(), depth->GetHeight());
		if (!targets.IsComplete) return nullptr;

		const glm::mat4 projection = camera.GetProjectionMatrix();
		const glm::mat4 inverseProjection = glm::inverse(projection);

		renderer.DisableDepthTest();
		normals->Bind(TextureSlots::Normal);
		depth->Bind(TextureSlots::Custom0);

		// Pass 1: occlusion, with a different rotation in each pixel of a 4x4 block
		targets.RawFramebuffer->Bind();
		m_Shader->Bind();
		m_Shader->SetMatrix4fv("u_View", camera.GetViewMatrix());
		m_Shader->SetMatrix4fv("u_Projection", projection);
		m_Shader->SetMatrix4fv("u_InvProjection", inverseProjection);
		m_Shader->SetFloat("u_Radius", m_Radius);
		m_Shader->SetFloat("u_Bias", m_Bias);
		m_Shader->SetFloat("u_Power", m_Power);
		quad.Render();

		// Pass 2: average each 4x4 block, but only over pixels of the same surface
		if (m_EnableBlur)
		{
			targets.BlurFramebuffer->Bind();
			m_BlurShader->Bind();
			m_BlurShader->SetMatrix4fv("u_View", camera.GetViewMatrix());
			m_BlurShader->SetMatrix4fv("u_InvProjection", inverseProjection);
			m_BlurShader->SetFloat("u_MaxDistance", 0.2f * m_Radius);
			targets.Raw->Bind(TextureSlots::Albedo);
			quad.Render();
			targets.Raw->Unbind();
		}

		// Both are attachments of other passes
		for (int slot : { TextureSlots::Normal, TextureSlots::Custom0 })
		{
			glActiveTexture(GL_TEXTURE0 + slot);
			glBindTexture(GL_TEXTURE_2D, 0);
		}

		targets.RawFramebuffer->Unbind();
		renderer.EnableDepthTest();
		return GetTexture(targets);
	}
}
