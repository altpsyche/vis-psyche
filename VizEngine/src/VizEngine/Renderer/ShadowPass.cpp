// VizEngine/src/VizEngine/Renderer/ShadowPass.cpp

#include "ShadowPass.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Core/Light.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <exception>

namespace VizEngine
{
	ShadowPass::ShadowPass(int resolution)
		: m_Resolution(resolution)
	{
		// Load shadow depth shader. The Shader constructor throws on failure, so catch it here:
		// without it the scene still renders, just without shadows.
		try
		{
			m_ShadowDepthShader = std::make_shared<Shader>("resources/shaders/shadow_depth.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("ShadowPass: Failed to load shadow depth shader: {}", e.what());
			m_IsValid = false;
			return;
		}

		// Load instanced variant (Chapter 35). Not fatal: without it, only instanced objects lose their shadows.
		try
		{
			m_InstancedShadowDepthShader = std::make_shared<Shader>("resources/shaders/shadow_depth_instanced.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("ShadowPass: Instanced objects will not cast shadows: {}", e.what());
		}

		m_IsValid = true;
		VP_CORE_INFO("ShadowPass created: {}x{}", resolution, resolution);
	}

	bool ShadowPass::CreateShadowMap(ShadowTargets& targets) const
	{
		// Create depth texture for shadow map
		targets.Map = std::make_shared<Texture>(
			m_Resolution, m_Resolution,
			GL_DEPTH_COMPONENT24,
			GL_DEPTH_COMPONENT,
			GL_FLOAT
		);

		// Configure for shadow sampling
		targets.Map->SetWrap(GL_CLAMP_TO_BORDER, GL_CLAMP_TO_BORDER);
		float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
		targets.Map->SetBorderColor(borderColor);

		// Create depth-only framebuffer
		targets.Target = std::make_shared<Framebuffer>(m_Resolution, m_Resolution);
		targets.Target->AttachDepthTexture(targets.Map);
		targets.Map->SetName("Shadow map");
		targets.Target->SetName("Shadow");

		if (!targets.Target->IsComplete())
		{
			VP_CORE_ERROR("ShadowPass: Framebuffer not complete!");
			return false;
		}
		return true;
	}

	ShadowData ShadowPass::Process(ShadowTargets& targets, Scene& scene, const std::vector<entt::entity>& casters,
	                               const DirectionalLight& light, Renderer& renderer, bool drawInstanced)
	{
		ShadowData result;

		if (!m_IsValid)
		{
			VP_CORE_ERROR("ShadowPass::Process called on invalid instance");
			return result;
		}

		// Here and not in SetResolution(), so that no pass and no debug view sees an empty map (Chapter 55b)
		if ((!targets.Map || targets.Map->GetWidth() != m_Resolution) && !CreateShadowMap(targets))
		{
			m_IsValid = false;
			return result;
		}

		glm::mat4 lightSpaceMatrix = ComputeLightSpaceMatrix(light);

		renderer.PushViewport();

		targets.Target->Bind();
		renderer.SetViewport(0, 0, m_Resolution, m_Resolution);
		renderer.ClearDepth();

		// Enable polygon offset to reduce shadow acne
		renderer.EnablePolygonOffset(2.0f, 4.0f);

		// Casters behind the light's near plane move onto it instead of being clipped (Chapter 35)
		renderer.EnableDepthClamp();

		m_ShadowDepthShader->Bind();
		m_ShadowDepthShader->SetMatrix4fv("u_LightSpaceMatrix", lightSpaceMatrix);

		// Regular objects: one u_Model per draw
		const entt::registry& registry = scene.GetRegistry();
		for (entt::entity entity : casters)
		{
			const auto [world, object] = registry.get<WorldTransform, MeshRenderer>(entity);
			const Material& surface = object.GetSurface();  // Pink for a missing mesh (Chapter 59)

			const glm::mat4& model = world.Matrix;
			m_ShadowDepthShader->SetMatrix4fv("u_Model", model);

			// Depth is all or nothing, so a blended surface casts a shadow from half opacity on (Chapter 42c)
			surface.BindAlpha(*m_ShadowDepthShader);
			if (surface.IsTransparent())
				m_ShadowDepthShader->SetFloat("u_AlphaCutoff", 0.5f);

			object.MeshPtr->Bind();
			renderer.Draw(object.MeshPtr->GetVertexArray(), object.MeshPtr->GetIndexBuffer(), *m_ShadowDepthShader);
		}

		// Instanced objects (Chapter 35): model matrices come from vertex attributes, not u_Model
		if (drawInstanced && m_InstancedShadowDepthShader)
		{
			m_InstancedShadowDepthShader->Bind();
			m_InstancedShadowDepthShader->SetMatrix4fv("u_LightSpaceMatrix", lightSpaceMatrix);

			for (auto [entity, object, instances] :
				scene.GetRegistry().view<MeshRenderer, Instances>(entt::exclude<Inactive>).each())
			{
				if (!object.MeshPtr) continue;

				object.MeshPtr->Bind();
				renderer.DrawInstanced(
					object.MeshPtr->GetVertexArray(),
					object.MeshPtr->GetIndexBuffer(),
					*m_InstancedShadowDepthShader,
					instances.Count
				);
			}
		}

		renderer.DisableDepthClamp();
		renderer.DisablePolygonOffset();
		targets.Target->Unbind();
		renderer.PopViewport();

		result.ShadowMap = targets.Map;
		result.LightSpaceMatrix = lightSpaceMatrix;
		result.Valid = true;
		targets.Last = result;
		return result;
	}

	glm::mat4 ShadowPass::ComputeLightSpaceMatrix(const DirectionalLight& light) const
	{
		glm::vec3 lightDir = light.GetDirection();
		glm::vec3 lightPos = -lightDir * 15.0f;

		// Handle degenerate up vector
		glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);
		if (glm::abs(glm::dot(lightDir, up)) > 0.999f)
		{
			up = glm::vec3(0.0f, 0.0f, 1.0f);
		}

		glm::mat4 lightView = glm::lookAt(lightPos, glm::vec3(0.0f), up);

		float orthoSize = 15.0f;
		glm::mat4 lightProjection = glm::ortho(
			-orthoSize, orthoSize,
			-orthoSize, orthoSize,
			0.1f, 30.0f
		);

		return lightProjection * lightView;
	}
}
