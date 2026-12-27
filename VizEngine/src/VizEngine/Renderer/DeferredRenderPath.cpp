// VizEngine/src/VizEngine/Renderer/DeferredRenderPath.cpp

#include "DeferredRenderPath.h"
#include "PBRMaterial.h"
#include "RenderView.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/GPUTimer.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Log.h"

#include "imgui.h"
#include <glad/glad.h>
#include <exception>
#include <utility>

namespace VizEngine
{
	DeferredRenderPath::DeferredRenderPath() = default;
	DeferredRenderPath::~DeferredRenderPath() = default;

	void DeferredRenderPath::OnAttach()
	{
		// Loads the culling shader and sets m_IsValid
		ForwardPlusRenderPath::OnAttach();
		if (!m_IsValid) return;

		try
		{
			m_GeometryShader = std::make_unique<Shader>("resources/shaders/gbuffer.shader");
			m_GeometryInstancedShader = std::make_unique<Shader>("resources/shaders/gbuffer_instanced.shader");
			m_LightingShader = std::make_unique<Shader>("resources/shaders/deferred_lighting.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("DeferredRenderPath: Failed to load shaders: {}", e.what());
			m_IsValid = false;
			return;
		}

		VP_CORE_INFO("DeferredRenderPath attached");
	}

	void DeferredRenderPath::OnDetach()
	{
		m_GeometryShader.reset();
		m_GeometryInstancedShader.reset();
		m_LightingShader.reset();

		ForwardPlusRenderPath::OnDetach();
	}

	bool GBuffer::Follow(const std::shared_ptr<Texture>& color, const std::shared_ptr<Texture>& depth)
	{
		if (!color || !depth) return false;
		if (Target && Color == color && Depth == depth)
			return true;

		Color = color;
		Depth = depth;
		const int width = Color->GetWidth();
		const int height = Color->GetHeight();

		Albedo = std::make_shared<Texture>(width, height, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
		Normals = std::make_shared<Texture>(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		Surface = std::make_shared<Texture>(width, height, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
		Emissive = std::make_shared<Texture>(width, height, GL_RGBA16F, GL_RGBA, GL_FLOAT);
		// As in the prepass: a blend of two normals belongs to neither surface
		Normals->SetFilter(GL_NEAREST, GL_NEAREST);

		Target = std::make_shared<Framebuffer>(width, height);
		Target->AttachColorTexture(Albedo, 0);
		Target->AttachColorTexture(Normals, 1);
		Target->AttachColorTexture(Surface, 2);
		Target->AttachColorTexture(Emissive, 3);
		Target->AttachDepthStencilTexture(Depth);
		Target->SetDrawBuffers(4);

		LightingTarget = std::make_shared<Framebuffer>(width, height);
		LightingTarget->AttachColorTexture(Color, 0);
		Albedo->SetName("G-buffer albedo");
		Normals->SetName("G-buffer normals");
		Surface->SetName("G-buffer material");
		Emissive->SetName("G-buffer emissive");
		Target->SetName("G-buffer");
		LightingTarget->SetName("Deferred lighting");

		if (!Target->IsComplete() || !LightingTarget->IsComplete())
		{
			VP_CORE_ERROR("DeferredRenderPath: Framebuffer not complete!");
			Target.reset();
			LightingTarget.reset();
			return false;
		}
		return true;
	}

	void DeferredRenderPath::Execute(const RenderPassData& data)
	{
		if (!data.View || !data.ScenePtr || !data.CameraPtr || !data.RendererPtr || !data.Material || !data.Quad || !data.VisibleObjects) return;

		GBuffer& gBuffer = data.View->Geometry;  // Chapter 67
		if (!gBuffer.Follow(data.TargetColor, data.TargetDepthStencil))
		{
			// Without a G-buffer the forward path still gives the right image
			ForwardPlusRenderPath::Execute(data);
			return;
		}

		auto& renderer = *data.RendererPtr;

		GeometryPass(data);
		ComputeAmbientOcclusion(data, gBuffer.Depth, gBuffer.Normals);  // Chapter 48
		ComputeReflections(data, gBuffer.Depth, gBuffer.Normals);       // Chapter 49
		m_LightsCulled = CullLights(data, gBuffer.Depth);
		GPUTimer::Scope scope(data.Timer, "Lighting");  // Chapter 50
		LightingPass(data);

		// From here on everything is drawn forward, on top of the lit image.
		// The instanced objects are in the depth buffer already, as after a prepass (Chapter 45)
		data.TargetFramebuffer->Bind();
		renderer.SetDepthFunc(GL_LEQUAL);
		renderer.SetDepthMask(false);
		RenderInstancedObjects(data);
		renderer.SetDepthMask(true);
		renderer.SetDepthFunc(GL_LESS);

		// ExecuteTransparent() expects these from Execute()
		SetupLighting(data);
		UploadTiles(*data.Material->GetShader(), data.View->Tiles);
	}

	void DeferredRenderPath::GeometryPass(const RenderPassData& data)
	{
		auto& scene = *data.ScenePtr;
		auto& renderer = *data.RendererPtr;
		auto& shader = *m_GeometryShader;
		GPUTimer::Scope scope(data.Timer, "G-buffer");  // Chapter 50

		data.View->Geometry.Target->Bind();

		// Clears all four color textures. Alpha 0 in the material texture marks the background
		const float empty[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		renderer.Clear(empty);

		const glm::mat4& view = data.CameraPtr->GetViewMatrix();
		const glm::mat4& projection = data.CameraPtr->GetProjectionMatrix();

		shader.Bind();
		shader.SetMatrix4fv("u_View", view);
		shader.SetMatrix4fv("u_Projection", projection);

		auto bindMap = [&shader](const char* toggle, const std::shared_ptr<Texture>& texture, int slot)
		{
			shader.SetBool(toggle, texture != nullptr);
			if (texture)
				texture->Bind(slot);
		};

		const entt::registry& registry = scene.GetRegistry();
		for (entt::entity entity : *data.VisibleObjects)
		{
			const auto [world, object] = registry.get<WorldTransform, MeshRenderer>(entity);
			const Material& material = object.GetSurface();
			if (material.IsTransparent()) continue;

			// Same limits as PBRMaterial
			shader.SetVec3("u_Albedo", glm::vec3(material.BaseColor));
			shader.SetFloat("u_Metallic", glm::clamp(material.Metallic, 0.0f, 1.0f));
			shader.SetFloat("u_Roughness", glm::clamp(material.Roughness, 0.05f, 1.0f));
			shader.SetFloat("u_AO", glm::clamp(material.AO, 0.0f, 1.0f));
			shader.SetVec3("u_EmissiveFactor", glm::max(material.EmissiveFactor, glm::vec3(0.0f)));

			material.BindAlpha(shader);  // Also binds the albedo texture (Chapter 42c)
			bindMap("u_UseNormalMap", data.UseNormalMaps ? material.NormalTexture : nullptr, TextureSlots::Normal);
			bindMap("u_UseMetallicRoughnessTexture", material.MetallicRoughnessTexture, TextureSlots::MetallicRoughness);
			bindMap("u_UseAOTexture", material.OcclusionTexture, TextureSlots::AO);
			bindMap("u_UseEmissiveTexture", material.EmissiveTexture, TextureSlots::Emissive);

			const glm::mat4& model = world.Matrix;
			shader.SetMatrix4fv("u_Model", model);
			shader.SetMatrix3fv("u_NormalMatrix", glm::transpose(glm::inverse(glm::mat3(model))));

			material.DoubleSided ? renderer.DisableFaceCulling() : renderer.EnableFaceCulling();
			object.MeshPtr->Bind();
			renderer.Draw(object.MeshPtr->GetVertexArray(), object.MeshPtr->GetIndexBuffer(), shader);
		}
		renderer.DisableFaceCulling();

		// Without an instanced shader nobody draws their color, so they must not leave depth either
		if (!data.InstancedShader) return;

		m_GeometryInstancedShader->Bind();
		m_GeometryInstancedShader->SetMatrix4fv("u_View", view);
		m_GeometryInstancedShader->SetMatrix4fv("u_Projection", projection);

		for (auto [entity, object, instances] :
			scene.GetRegistry().view<MeshRenderer, Instances>(entt::exclude<Inactive>).each())
		{
			if (!object.MeshPtr) continue;

			object.MeshPtr->Bind();
			renderer.DrawInstanced(object.MeshPtr->GetVertexArray(), object.MeshPtr->GetIndexBuffer(),
				*m_GeometryInstancedShader, instances.Count);
		}
	}

	void DeferredRenderPath::LightingPass(const RenderPassData& data)
	{
		auto& renderer = *data.RendererPtr;
		auto& shader = *m_LightingShader;

		data.View->Geometry.LightingTarget->Bind();
		renderer.ClearColor(data.ClearColor);
		renderer.DisableDepthTest();

		shader.Bind();
		shader.SetMatrix4fv("u_InvViewProjection", glm::inverse(data.CameraPtr->GetViewProjectionMatrix()));
		UploadLighting(shader, data);
		UploadTiles(shader, data.View->Tiles);

		// What PBRMaterial does for the forward shader
		const bool iblValid = data.UseIBL && data.IrradianceMap && data.PrefilteredMap && data.BRDFLut;
		shader.SetBool("u_UseIBL", iblValid);
		if (iblValid)
		{
			data.IrradianceMap->Bind(TextureSlots::Irradiance);
			data.PrefilteredMap->Bind(TextureSlots::Prefiltered);
			data.BRDFLut->Bind(TextureSlots::BRDF_LUT);
		}
		if (data.Shadow.Valid && data.Shadow.ShadowMap)
			data.Shadow.ShadowMap->Bind(TextureSlots::ShadowMap);
		shader.SetVec3("u_LowerHemisphereColor", data.LowerHemisphereColor);
		shader.SetFloat("u_LowerHemisphereIntensity", glm::clamp(data.LowerHemisphereIntensity, 0.0f, 1.0f));

		const std::pair<const Texture*, int> gBuffer[] = {
			{ data.View->Geometry.Albedo.get(), TextureSlots::Albedo },
			{ data.View->Geometry.Normals.get(), TextureSlots::Normal },
			{ data.View->Geometry.Surface.get(), TextureSlots::MetallicRoughness },
			{ data.View->Geometry.Emissive.get(), TextureSlots::Emissive },
			{ data.View->Geometry.Depth.get(), TextureSlots::Custom0 }
		};
		for (const auto& [texture, slot] : gBuffer)
			texture->Bind(slot);

		data.Quad->Render();

		// All five are attachments of the passes that follow, now or in the next frame
		for (const auto& [texture, slot] : gBuffer)
		{
			glActiveTexture(GL_TEXTURE0 + slot);
			texture->Unbind();
		}

		renderer.EnableDepthTest();
	}

	void DeferredRenderPath::OnImGuiDebug(const RenderView& view)
	{
		ForwardPlusRenderPath::OnImGuiDebug(view);
		if (!view.Geometry.Target) return;

		const float width = 320.0f;
		const float height = width * view.Geometry.Target->GetHeight() / view.Geometry.Target->GetWidth();
		auto show = [&](const char* label, const Texture& texture)
		{
			ImGui::Text("%s", label);
			// OpenGL textures start at the bottom, ImGui images at the top
			ImGui::Image(reinterpret_cast<void*>(static_cast<uintptr_t>(texture.GetID())),
				ImVec2(width, height), ImVec2(0, 1), ImVec2(1, 0));
		};
		show("Albedo", *view.Geometry.Albedo);
		show("World normals", *view.Geometry.Normals);
		show("Roughness (red), AO (green), metallic (blue)", *view.Geometry.Surface);
		show("Emissive", *view.Geometry.Emissive);
	}
}
