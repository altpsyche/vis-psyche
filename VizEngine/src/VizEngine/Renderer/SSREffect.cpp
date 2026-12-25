// VizEngine/src/VizEngine/Renderer/SSREffect.cpp

#include "SSREffect.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <exception>

namespace VizEngine
{
	SSREffect::SSREffect(int width, int height)
	{
		try
		{
			m_Shader = std::make_shared<Shader>("resources/shaders/ssr.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("SSREffect: Failed to load shader: {}", e.what());
			return;
		}

		m_IsValid = CreateFramebuffer(width, height);
		if (m_IsValid)
			VP_CORE_INFO("SSREffect created: {}x{}, {} steps", width, height, m_StepCount);
	}

	bool SSREffect::CreateFramebuffer(int width, int height)
	{
		// Process() fills the mipmaps, and the lighting reads a smaller one for a rougher surface
		m_Texture = std::make_shared<Texture>(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		m_Texture->SetFilter(GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);

		m_Framebuffer = std::make_shared<Framebuffer>(width, height);
		m_Framebuffer->AttachColorTexture(m_Texture, 0);

		// Same format as the HDR color, StoreFrame() copies it bit by bit
		m_LastColor = std::make_shared<Texture>(width, height, GL_RGB16F, GL_RGB, GL_FLOAT);
		m_HasLastFrame = false;

		m_Texture->SetName("SSR");
		m_Framebuffer->SetName("SSR");
		m_LastColor->SetName("SSR last frame");

		const bool complete = m_Framebuffer->IsComplete();
		m_Framebuffer->Unbind();

		if (!complete)
			VP_CORE_ERROR("SSREffect: Framebuffer not complete!");
		return complete;
	}

	void SSREffect::OnResize(int width, int height)
	{
		if (!m_Shader) return;
		m_IsValid = CreateFramebuffer(width, height);
	}

	std::shared_ptr<Texture> SSREffect::Process(const Camera& camera, Renderer& renderer, FullscreenQuad& quad,
		const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals)
	{
		if (!m_IsValid || !m_HasLastFrame || !depth || !normals) return nullptr;

		const glm::mat4 view = camera.GetViewMatrix();
		const glm::mat4 projection = camera.GetProjectionMatrix();

		renderer.DisableDepthTest();
		m_LastColor->Bind(TextureSlots::Albedo);
		normals->Bind(TextureSlots::Normal);
		depth->Bind(TextureSlots::Custom0);

		m_Framebuffer->Bind();
		m_Shader->Bind();
		m_Shader->SetMatrix4fv("u_View", view);
		m_Shader->SetMatrix4fv("u_Projection", projection);
		m_Shader->SetMatrix4fv("u_InvProjection", glm::inverse(projection));
		m_Shader->SetMatrix4fv("u_ViewToLastClip", m_LastViewProjection * glm::inverse(view));
		m_Shader->SetInt("u_StepCount", m_StepCount);
		m_Shader->SetFloat("u_MaxDistance", m_MaxDistance);
		m_Shader->SetFloat("u_Thickness", m_Thickness);
		quad.Render();
		m_Framebuffer->Unbind();

		glGenerateTextureMipmap(m_Texture->GetID());

		// Depth and normals are attachments of other passes
		for (int slot : { TextureSlots::Albedo, TextureSlots::Normal, TextureSlots::Custom0 })
		{
			glActiveTexture(GL_TEXTURE0 + slot);
			glBindTexture(GL_TEXTURE_2D, 0);
		}

		renderer.EnableDepthTest();
		return m_Texture;
	}

	void SSREffect::StoreFrame(const Texture& color, const Camera& camera)
	{
		if (!m_IsValid) return;

		glCopyImageSubData(color.GetID(), GL_TEXTURE_2D, 0, 0, 0, 0,
			m_LastColor->GetID(), GL_TEXTURE_2D, 0, 0, 0, 0,
			m_LastColor->GetWidth(), m_LastColor->GetHeight(), 1);
		m_LastViewProjection = camera.GetViewProjectionMatrix();
		m_HasLastFrame = true;
	}
}
