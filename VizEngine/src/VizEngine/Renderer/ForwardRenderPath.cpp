// VizEngine/src/VizEngine/Renderer/ForwardRenderPath.cpp

#include "ForwardRenderPath.h"
#include "LightManager.h"
#include "SSAOEffect.h"
#include "SSREffect.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/GPUTimer.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Core/Light.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Renderer/PBRMaterial.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <algorithm>

namespace VizEngine
{
	void ForwardRenderPath::OnAttach(int /*width*/, int /*height*/)
	{
		m_IsValid = true;
		VP_CORE_INFO("ForwardRenderPath attached");
	}

	void ForwardRenderPath::OnDetach()
	{
		m_AmbientOcclusion.reset();
		m_Reflections.reset();
		m_IsValid = false;
		VP_CORE_INFO("ForwardRenderPath detached");
	}

	void ForwardRenderPath::Execute(const RenderPassData& data)
	{
		if (!data.ScenePtr || !data.CameraPtr || !data.RendererPtr || !data.Material || !data.VisibleObjects) return;
		if (!data.TargetFramebuffer) return;

		// SSAO and SSR draw into framebuffers of their own, so they come before we bind ours (Chapters 48, 49)
		const bool hasPrepass = data.Prepass && data.Prepass->Valid;
		const std::shared_ptr<Texture> depth = hasPrepass ? data.Prepass->DepthTexture : nullptr;
		const std::shared_ptr<Texture> normals = hasPrepass ? data.Prepass->NormalTexture : nullptr;
		ComputeAmbientOcclusion(data, depth, normals);
		ComputeReflections(data, depth, normals);

		GPUTimer::Scope scope(data.Timer, "Lighting");  // Chapter 50

		// Bind HDR framebuffer
		data.TargetFramebuffer->Bind();

		// After a prepass (Chapter 45) the depth is already final: keep it, and shade only the
		// fragments that match it. GL_LESS would reject every one of them
		if (hasPrepass)
		{
			data.RendererPtr->ClearColor(data.ClearColor);
			data.RendererPtr->SetDepthFunc(GL_LEQUAL);
			data.RendererPtr->SetDepthMask(false);
		}
		else
		{
			data.RendererPtr->Clear(data.ClearColor);
		}

		// Setup per-frame lighting uniforms
		SetupLighting(data);

		RenderOpaqueObjects(data);

		if (hasPrepass)
		{
			data.RendererPtr->SetDepthMask(true);
			data.RendererPtr->SetDepthFunc(GL_LESS);
		}
	}

	void ForwardRenderPath::SetupLighting(const RenderPassData& data)
	{
		auto& material = *data.Material;
		auto shader = material.GetShader();
		shader->Bind();

		// Camera matrices — set directly on shader (not through material parameter map)
		shader->SetMatrix4fv("u_View", data.CameraPtr->GetViewMatrix());
		shader->SetMatrix4fv("u_Projection", data.CameraPtr->GetProjectionMatrix());
		UploadLighting(*shader, data);

		// Shadow map and IBL textures go through the material (texture slots)
		if (data.Shadow.Valid && data.Shadow.ShadowMap)
			material.SetShadowMap(data.Shadow.ShadowMap);

		const bool iblValid = data.UseIBL && data.IrradianceMap && data.PrefilteredMap && data.BRDFLut;
		material.SetUseIBL(iblValid);
		// Also without IBL: the material would keep the maps of the last sky in memory (Chapter 58b)
		material.SetIrradianceMap(data.IrradianceMap);
		material.SetPrefilteredMap(data.PrefilteredMap);
		material.SetBRDFLUT(data.BRDFLut);

		// Lower hemisphere fallback — via material (stored as vec3/float, no matrix risk)
		material.SetLowerHemisphereColor(data.LowerHemisphereColor);
		material.SetLowerHemisphereIntensity(data.LowerHemisphereIntensity);
	}

	void ForwardRenderPath::UploadLighting(Shader& shader, const RenderPassData& data)
	{
		shader.SetVec3("u_ViewPos", data.CameraPtr->GetPosition());

		// Point lights — SSBO already uploaded + bound by SceneRenderer before Execute().
		// Just tell the shader how many entries are valid.
		if (data.Lights)
		{
			shader.SetInt("u_PointLightCount", data.Lights->GetPointLightCount());
		}
		else
		{
			shader.SetInt("u_PointLightCount", 0);
		}

		// Directional light — single light, cheap to upload as uniforms.
		if (data.Lights && data.Lights->HasDirectionalLight())
		{
			const auto& dl = data.Lights->GetDirectionalLight();
			shader.SetBool("u_UseDirLight", true);
			shader.SetVec3("u_DirLightDirection", dl.GetDirection());
			shader.SetVec3("u_DirLightColor", dl.Diffuse);
		}
		else
		{
			shader.SetBool("u_UseDirLight", false);
		}

		// Shadow mapping
		if (data.Shadow.Valid && data.Shadow.ShadowMap)
			shader.SetMatrix4fv("u_LightSpaceMatrix", data.Shadow.LightSpaceMatrix);

		// IBL
		const bool iblValid = data.UseIBL && data.IrradianceMap && data.PrefilteredMap && data.BRDFLut;
		shader.SetFloat("u_IBLIntensity", iblValid ? data.IBLIntensity : 0.0f);
		if (iblValid)
			shader.SetFloat("u_MaxReflectionLOD", 4.0f);

		UploadAmbientOcclusion(shader);

		// Chapter 49
		shader.SetBool("u_UseSSR", m_Reflections != nullptr);
		if (m_Reflections)
			m_Reflections->Bind(TextureSlots::Custom2);
	}

	void ForwardRenderPath::ComputeAmbientOcclusion(const RenderPassData& data,
		const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals)
	{
		m_AmbientOcclusion = nullptr;
		if (!data.SSAO || !data.Quad || !depth || !normals) return;

		GPUTimer::Scope scope(data.Timer, "SSAO");
		m_AmbientOcclusion = data.SSAO->Process(*data.CameraPtr, *data.RendererPtr, *data.Quad, depth, normals);
	}

	void ForwardRenderPath::ComputeReflections(const RenderPassData& data,
		const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals)
	{
		m_Reflections = nullptr;
		if (!data.SSR || !data.Quad || !depth || !normals) return;

		GPUTimer::Scope scope(data.Timer, "SSR");
		m_Reflections = data.SSR->Process(*data.CameraPtr, *data.RendererPtr, *data.Quad, depth, normals);
	}

	void ForwardRenderPath::UploadAmbientOcclusion(Shader& shader)
	{
		shader.SetBool("u_UseSSAO", m_AmbientOcclusion != nullptr);
		if (m_AmbientOcclusion)
			m_AmbientOcclusion->Bind(TextureSlots::Custom1);
	}

	void ForwardRenderPath::RenderOpaqueObjects(const RenderPassData& data)
	{
		// Opaque objects first (transparent ones wait for ExecuteTransparent)
		const entt::registry& registry = data.ScenePtr->GetRegistry();
		for (entt::entity entity : *data.VisibleObjects)
		{
			const auto [world, object] = registry.get<WorldTransform, MeshRenderer>(entity);
			if (!object.GetSurface().IsTransparent())
				RenderSingleObject(world.Matrix, object, data);
		}
		data.RendererPtr->DisableFaceCulling();  // RenderSingleObject() may leave it on (Chapter 42c)

		RenderInstancedObjects(data);
	}

	void ForwardRenderPath::RenderInstancedObjects(const RenderPassData& data)
	{
		for (auto [entity, object, instances] :
			data.ScenePtr->GetRegistry().view<MeshRenderer, Instances>(entt::exclude<Inactive>).each())
		{
			if (object.MeshPtr)
				RenderInstancedObject(object, instances.Count, data);
		}
	}

	void ForwardRenderPath::ExecuteTransparent(const RenderPassData& data)
	{
		if (!data.ScenePtr || !data.CameraPtr || !data.RendererPtr || !data.Material || !data.VisibleObjects) return;

		auto& renderer = *data.RendererPtr;

		// Occlusion and reflections belong to the opaque surface behind the glass, not to the glass
		// (Chapters 48, 49). This also leaves the shared shader without them for whoever uses it next
		auto shader = data.Material->GetShader();
		shader->Bind();
		shader->SetBool("u_UseSSAO", false);
		shader->SetBool("u_UseSSR", false);

		auto& registry = data.ScenePtr->GetRegistry();
		std::vector<entt::entity> transparentObjects;
		for (entt::entity entity : *data.VisibleObjects)
		{
			if (registry.get<MeshRenderer>(entity).GetSurface().IsTransparent())
				transparentObjects.push_back(entity);
		}

		// The other lighting uniforms are still set from Execute()
		// Sort and render transparent objects back-to-front
		if (!transparentObjects.empty())
		{
			glm::vec3 camPos = data.CameraPtr->GetPosition();
			std::sort(transparentObjects.begin(), transparentObjects.end(),
				[&](entt::entity a, entt::entity b) {
					float distA = glm::length(registry.get<WorldTransform>(a).GetPosition() - camPos);
					float distB = glm::length(registry.get<WorldTransform>(b).GetPosition() - camPos);
					return distA > distB;
				});

			renderer.EnableBlending();
			renderer.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			renderer.SetDepthMask(false);

			for (entt::entity entity : transparentObjects)
			{
				RenderSingleObject(registry.get<WorldTransform>(entity).Matrix, registry.get<MeshRenderer>(entity), data);
			}

			renderer.DisableFaceCulling();
			renderer.SetDepthMask(true);
			renderer.DisableBlending();
		}

		// The shared material would keep the maps of the last object alive, also after somebody has
		// deleted that object. Every path ends here, so once is enough (Chapter 56)
		data.Material->SetAlbedoTexture(nullptr);
		data.Material->SetNormalTexture(nullptr);
		data.Material->SetMetallicRoughnessTexture(nullptr);
		data.Material->SetAOTexture(nullptr);
		data.Material->SetEmissiveTexture(nullptr);
	}

	void ForwardRenderPath::RenderSingleObject(const glm::mat4& model, const MeshRenderer& object,
		const RenderPassData& data)
	{
		const Material& surface = object.GetSurface();
		auto& material = *data.Material;
		auto shader = material.GetShader();
		auto& renderer = *data.RendererPtr;

		// Set PBR properties via material (uploaded during material.Bind())
		material.SetAlbedo(glm::vec3(surface.BaseColor));
		material.SetAlpha(surface.BaseColor.a);
		material.SetAlphaCutoff(surface.GetCutoff());
		material.SetMetallic(surface.Metallic);
		material.SetRoughness(surface.Roughness);
		material.SetAO(surface.AO);

		// Shared material: every map is set or cleared per object, or the previous object's map would leak onto this one
		material.SetAlbedoTexture(surface.BaseColorTexture);
		material.SetNormalTexture(data.UseNormalMaps ? surface.NormalTexture : nullptr);
		material.SetMetallicRoughnessTexture(surface.MetallicRoughnessTexture);
		material.SetAOTexture(surface.OcclusionTexture);
		material.SetEmissiveTexture(surface.EmissiveTexture);
		material.SetEmissiveFactor(surface.EmissiveFactor);

		// Bind material: shader + textures + PBR uniform upload
		material.Bind();

		// Set per-object matrices directly on shader (after Bind ensures shader is active)
		glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));
		shader->SetMatrix4fv("u_Model", model);
		shader->SetMatrix3fv("u_NormalMatrix", normalMatrix);

		// Without the back faces, glass has one layer per object (Chapter 33)
		surface.DoubleSided ? renderer.DisableFaceCulling() : renderer.EnableFaceCulling();

		object.MeshPtr->Bind();
		renderer.Draw(object.MeshPtr->GetVertexArray(), object.MeshPtr->GetIndexBuffer(), *shader);
	}

	void ForwardRenderPath::RenderInstancedObject(const MeshRenderer& object, int count, const RenderPassData& data)
	{
		if (!data.InstancedShader) return;

		auto& renderer = *data.RendererPtr;
		auto& shader = *data.InstancedShader;

		shader.Bind();
		shader.SetMatrix4fv("u_View", data.CameraPtr->GetViewMatrix());
		shader.SetMatrix4fv("u_Projection", data.CameraPtr->GetProjectionMatrix());
		shader.SetVec3("u_ViewPos", data.CameraPtr->GetPosition());

		if (data.Lights && data.Lights->HasDirectionalLight())
		{
			const auto& dl = data.Lights->GetDirectionalLight();
			shader.SetVec3("u_DirLightDirection", dl.GetDirection());
			shader.SetVec3("u_DirLightColor", dl.Diffuse);
		}
		else
		{
			shader.SetVec3("u_DirLightColor", glm::vec3(0.0f));
		}

		shader.SetVec3("u_ObjectColor", glm::vec3(object.Surface->BaseColor));
		UploadAmbientOcclusion(shader);

		object.MeshPtr->Bind();
		renderer.DrawInstanced(
			object.MeshPtr->GetVertexArray(),
			object.MeshPtr->GetIndexBuffer(),
			shader,
			count
		);

		// Re-bind the PBR material shader so subsequent objects use the correct program
		if (data.Material)
			data.Material->GetShader()->Bind();
	}

	void ForwardRenderPath::OnResize(int /*width*/, int /*height*/)
	{
		// Forward path has no path-specific framebuffers to resize
	}
}
