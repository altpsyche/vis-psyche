// VizEngine/src/VizEngine/Renderer/DepthNormalPrepass.cpp

#include "DepthNormalPrepass.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <exception>

namespace VizEngine
{
	DepthNormalPrepass::DepthNormalPrepass(int width, int height, std::shared_ptr<Texture> depthTexture)
	{
		// Both shaders are required. The main pass does not write depth after a prepass,
		// so an object that is missing here would have no depth at all
		try
		{
			m_Shader = std::make_shared<Shader>("resources/shaders/depth_normal.shader");
			m_InstancedShader = std::make_shared<Shader>("resources/shaders/depth_normal_instanced.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("DepthNormalPrepass: Failed to load shaders: {}", e.what());
			return;
		}

		m_IsValid = CreateFramebuffer(width, height, depthTexture);
		if (m_IsValid)
			VP_CORE_INFO("DepthNormalPrepass created: {}x{}", width, height);
	}

	bool DepthNormalPrepass::CreateFramebuffer(int width, int height, std::shared_ptr<Texture> depthTexture)
	{
		m_DepthTexture = depthTexture;

		// 16-bit float stores negative components, so the normals need no [0, 1] encoding
		m_NormalTexture = std::make_shared<Texture>(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);

		// A blend of two normals across an object edge is the normal of neither
		m_NormalTexture->SetFilter(GL_NEAREST, GL_NEAREST);

		m_Framebuffer = std::make_shared<Framebuffer>(width, height);
		m_Framebuffer->AttachColorTexture(m_NormalTexture, 0);
		m_Framebuffer->AttachDepthStencilTexture(m_DepthTexture);
		m_NormalTexture->SetName("Prepass normals");
		m_Framebuffer->SetName("Prepass");

		const bool complete = m_Framebuffer->IsComplete();
		m_Framebuffer->Unbind();

		if (!complete)
			VP_CORE_ERROR("DepthNormalPrepass: Framebuffer not complete!");
		return complete;
	}

	void DepthNormalPrepass::OnResize(int width, int height, std::shared_ptr<Texture> depthTexture)
	{
		if (!m_Shader || !m_InstancedShader) return;
		m_IsValid = CreateFramebuffer(width, height, depthTexture);
	}

	PrepassOutput DepthNormalPrepass::Process(Scene& scene, const std::vector<entt::entity>& objects, Camera& camera,
		Renderer& renderer, bool drawInstanced, bool useNormalMaps)
	{
		PrepassOutput result;

		if (!m_IsValid)
		{
			VP_CORE_ERROR("DepthNormalPrepass::Process called on invalid instance");
			return result;
		}

		m_Framebuffer->Bind();

		// Zero normal and zero alpha mark the background
		const float background[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		renderer.Clear(background);

		const glm::mat4 view = camera.GetViewMatrix();
		const glm::mat4 projection = camera.GetProjectionMatrix();

		m_Shader->Bind();
		m_Shader->SetMatrix4fv("u_View", view);
		m_Shader->SetMatrix4fv("u_Projection", projection);

		// Transparent objects are left out: they would hide the opaque objects behind them
		const entt::registry& registry = scene.GetRegistry();
		for (entt::entity entity : objects)
		{
			const auto [world, object] = registry.get<WorldTransform, MeshRenderer>(entity);
			const Material& surface = object.GetSurface();  // Pink for a missing mesh (Chapter 59)
			if (surface.IsTransparent()) continue;

			const glm::mat4& model = world.Matrix;
			m_Shader->SetMatrix4fv("u_Model", model);
			m_Shader->SetMatrix3fv("u_NormalMatrix", glm::transpose(glm::inverse(glm::mat3(model))));

			const bool hasNormalMap = useNormalMaps && surface.NormalTexture;
			m_Shader->SetBool("u_UseNormalMap", hasNormalMap);
			if (hasNormalMap)
				surface.NormalTexture->Bind(TextureSlots::Normal);

			// The main pass draws the same fragments and faces (Chapter 42c)
			surface.BindAlpha(*m_Shader);
			surface.DoubleSided ? renderer.DisableFaceCulling() : renderer.EnableFaceCulling();

			object.MeshPtr->Bind();
			renderer.Draw(object.MeshPtr->GetVertexArray(), object.MeshPtr->GetIndexBuffer(), *m_Shader);
		}
		renderer.DisableFaceCulling();

		if (drawInstanced)
		{
			m_InstancedShader->Bind();
			m_InstancedShader->SetMatrix4fv("u_View", view);
			m_InstancedShader->SetMatrix4fv("u_Projection", projection);

			for (auto [entity, object, instances] :
				scene.GetRegistry().view<MeshRenderer, Instances>(entt::exclude<Inactive>).each())
			{
				if (!object.MeshPtr) continue;

				object.MeshPtr->Bind();
				renderer.DrawInstanced(
					object.MeshPtr->GetVertexArray(),
					object.MeshPtr->GetIndexBuffer(),
					*m_InstancedShader,
					instances.Count
				);
			}
		}

		m_Framebuffer->Unbind();

		result.DepthTexture = m_DepthTexture;
		result.NormalTexture = m_NormalTexture;
		result.Valid = true;
		return result;
	}
}
