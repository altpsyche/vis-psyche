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
	SSREffect::SSREffect()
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

		m_IsValid = true;
		VP_CORE_INFO("SSREffect created: {} steps", m_StepCount);
	}

	void SSRTargets::Resize(int width, int height)
	{
		if (Reflections && Reflections->GetWidth() == width && Reflections->GetHeight() == height) return;

		// Process() fills the mipmaps, and the lighting reads a smaller one for a rougher surface
		Reflections = std::make_shared<Texture>(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		Reflections->SetFilter(GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);

		Target = std::make_shared<Framebuffer>(width, height);
		Target->AttachColorTexture(Reflections, 0);

		Reflections->SetName("SSR");
		Target->SetName("SSR");

		IsComplete = Target->IsComplete();
		Target->Unbind();

		if (!IsComplete)
			VP_CORE_ERROR("SSREffect: Framebuffer not complete!");
	}

	std::shared_ptr<Texture> SSREffect::Process(SSRTargets& targets, const SSRHistory& last, const Camera& camera, Renderer& renderer, FullscreenQuad& quad,
		const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals)
	{
		if (!m_IsValid || !last.IsValid || !depth || !normals) return nullptr;
		targets.Resize(depth->GetWidth(), depth->GetHeight());
		if (!targets.IsComplete) return nullptr;

		const glm::mat4 view = camera.GetViewMatrix();
		const glm::mat4 projection = camera.GetProjectionMatrix();

		renderer.DisableDepthTest();
		last.Color->Bind(TextureSlots::Albedo);
		normals->Bind(TextureSlots::Normal);
		depth->Bind(TextureSlots::Custom0);

		targets.Target->Bind();
		m_Shader->Bind();
		m_Shader->SetMatrix4fv("u_View", view);
		m_Shader->SetMatrix4fv("u_Projection", projection);
		m_Shader->SetMatrix4fv("u_InvProjection", glm::inverse(projection));
		m_Shader->SetMatrix4fv("u_ViewToLastClip", last.ViewProjection * glm::inverse(view));
		m_Shader->SetInt("u_StepCount", m_StepCount);
		m_Shader->SetFloat("u_MaxDistance", m_MaxDistance);
		m_Shader->SetFloat("u_Thickness", m_Thickness);
		quad.Render();
		targets.Target->Unbind();

		glGenerateTextureMipmap(targets.Reflections->GetID());

		// Depth and normals are attachments of other passes
		for (int slot : { TextureSlots::Albedo, TextureSlots::Normal, TextureSlots::Custom0 })
		{
			glActiveTexture(GL_TEXTURE0 + slot);
			glBindTexture(GL_TEXTURE_2D, 0);
		}

		renderer.EnableDepthTest();
		return targets.Reflections;
	}

	void SSREffect::StoreFrame(SSRHistory& last, const Texture& color, const Camera& camera)
	{
		if (!m_IsValid) return;

		// Same format as the HDR color, because we copy it bit by bit
		const int width = color.GetWidth();
		const int height = color.GetHeight();
		if (!last.Color || last.Color->GetWidth() != width || last.Color->GetHeight() != height)
		{
			last.Color = std::make_shared<Texture>(width, height, GL_RGB16F, GL_RGB, GL_FLOAT);
			last.Color->SetName("SSR last frame");
		}

		glCopyImageSubData(color.GetID(), GL_TEXTURE_2D, 0, 0, 0, 0,
			last.Color->GetID(), GL_TEXTURE_2D, 0, 0, 0, 0,
			width, height, 1);
		last.ViewProjection = camera.GetViewProjectionMatrix();
		last.IsValid = true;
	}
}
