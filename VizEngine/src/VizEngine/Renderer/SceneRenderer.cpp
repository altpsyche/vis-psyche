// VizEngine/src/VizEngine/Renderer/SceneRenderer.cpp

#include "SceneRenderer.h"
#include "RenderPath.h"
#include "ForwardRenderPath.h"
#include "ForwardPlusRenderPath.h"
#include "DeferredRenderPath.h"
#include "ShadowPass.h"
#include "DepthNormalPrepass.h"
#include "SSAOEffect.h"
#include "SSREffect.h"
#include "PostProcessPipeline.h"
#include "PBRMaterial.h"
#include "LightManager.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/Core/Scene.h"
#include "VizEngine/Core/SceneObject.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Core/Light.h"
#include "VizEngine/Core/Mesh.h"
#include "VizEngine/Renderer/Skybox.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>

namespace VizEngine
{
	SceneRenderer::SceneRenderer(int width, int height)
		: m_Width(width), m_Height(height)
	{
		// Create HDR framebuffer
		CreateHDRFramebuffer(width, height);

		// Create shared fullscreen quad
		m_FullscreenQuad = std::make_shared<FullscreenQuad>();

		// Create shadow pass
		m_ShadowPass = std::make_unique<ShadowPass>(2048);

		// Create depth/normal prepass (Chapter 45), it shares the depth texture of the HDR framebuffer
		m_DepthPrepass = std::make_unique<DepthNormalPrepass>(width, height, m_HDRDepthTexture);

		// Create ambient occlusion (Chapter 48)
		m_SSAO = std::make_unique<SSAOEffect>(width, height);

		// Create screen-space reflections (Chapter 49)
		m_SSR = std::make_unique<SSREffect>(width, height);

		// Create post-processing pipeline
		m_PostProcess = std::make_unique<PostProcessPipeline>(width, height);

		// Create light manager (Chapter 44)
		m_LightManager = std::make_unique<LightManager>();

		// Default to forward rendering
		m_ActivePath = std::make_unique<ForwardRenderPath>();
		m_ActivePath->OnAttach(width, height);
		m_CurrentPathType = RenderPathType::Forward;

		VP_CORE_INFO("SceneRenderer created: {}x{}, path={}", width, height, m_ActivePath->GetName());
	}

	SceneRenderer::~SceneRenderer()
	{
		if (m_ActivePath)
			m_ActivePath->OnDetach();
	}

	void SceneRenderer::Render(Scene& scene, Camera& camera, Renderer& renderer)
	{
		if (!m_HDREnabled || !m_HDRFramebuffer || !m_PBRMaterial || !m_DefaultLitShader)
			return;

		// =====================================================================
		// 0. Light upload (Chapter 44) — convert + stream to SSBO before any pass
		// =====================================================================
		m_LightManager->Upload();
		m_LightManager->Bind(0);

		// =====================================================================
		// 1. Shadow Pass (shared across all render paths)
		// =====================================================================
		// Without an instanced shader the main pass skips instanced objects, so no other pass may draw them
		const bool drawInstanced = m_InstancedShader != nullptr;

		ShadowData shadowData;
		if (m_ShadowPass && m_ShadowPass->IsValid() && m_LightManager->HasDirectionalLight())
		{
			shadowData = m_ShadowPass->Process(scene, m_LightManager->GetDirectionalLight(), renderer, drawInstanced);
		}

		// =====================================================================
		// 2. Depth/Normal Prepass (Chapter 45)
		// =====================================================================
		const bool pathReady = m_ActivePath && m_ActivePath->IsValid();
		PrepassOutput prepassOutput;
		// A path with a G-buffer writes its own depth and normals (Chapter 47)
		// SSAO and SSR need depth and normals from one of the two (Chapters 48, 49)
		const bool useSSAO = m_EnableSSAO && m_SSAO && m_SSAO->IsValid();
		const bool useIBL = m_UseIBL && m_IrradianceMap && m_PrefilteredMap && m_BRDFLut;
		const bool useSSR = m_EnableSSR && useIBL && m_SSR && m_SSR->IsValid();
		const bool wantsPrepass = pathReady && (m_ActivePath->NeedsDepthPrepass()
			|| ((m_EnableDepthPrepass || useSSAO || useSSR) && !m_ActivePath->ProvidesGBufferDepth()));
		if (wantsPrepass
			&& m_DepthPrepass && m_DepthPrepass->IsValid())
		{
			prepassOutput = m_DepthPrepass->Process(scene, camera, renderer, drawInstanced);
		}

		// =====================================================================
		// 3. Main Render Path: opaque objects (polymorphic dispatch)
		// =====================================================================
		RenderPassData passData;
		if (pathReady)
		{
			passData.ScenePtr = &scene;
			passData.CameraPtr = &camera;
			passData.RendererPtr = &renderer;
			passData.Shadow = shadowData;
			passData.Prepass = prepassOutput.Valid ? &prepassOutput : nullptr;
			passData.TargetFramebuffer = m_HDRFramebuffer;
			passData.TargetColor = m_HDRColorTexture;
			passData.TargetDepthStencil = m_HDRDepthTexture;
			passData.Material = m_PBRMaterial;
			passData.InstancedShader = m_InstancedShader;
			passData.Quad = m_FullscreenQuad;
			passData.IrradianceMap = m_IrradianceMap;
			passData.PrefilteredMap = m_PrefilteredMap;
			passData.BRDFLut = m_BRDFLut;
			passData.UseIBL = useIBL;
			passData.IBLIntensity = m_IBLIntensity;
			passData.Lights = m_LightManager.get();
			passData.SSAO = useSSAO ? m_SSAO.get() : nullptr;
			passData.SSR = useSSR ? m_SSR.get() : nullptr;
			passData.LowerHemisphereColor = m_LowerHemisphereColor;
			passData.LowerHemisphereIntensity = m_LowerHemisphereIntensity;
			std::copy(std::begin(m_ClearColor), std::end(m_ClearColor), std::begin(passData.ClearColor));

			m_ActivePath->Execute(passData);
		}

		// Re-bind HDR framebuffer to ensure skybox, transparents and outlines render to correct target
		// (in case Execute() unbound it or the main pass was skipped)
		m_HDRFramebuffer->Bind();

		// =====================================================================
		// 4. Skybox (after opaque so hidden sky is skipped, before transparent so glass blends over it)
		// =====================================================================
		if (m_ShowSkybox && m_Skybox)
		{
			m_Skybox->Render(camera);
		}

		// Keep this picture for the reflections of the next frame (Chapter 49). Glass and outlines are not
		// in the depth buffer, so their color would stick to the surfaces behind them
		if (useSSR && pathReady)
			m_SSR->StoreFrame(*m_HDRColorTexture, camera);
		else if (m_SSR)
			m_SSR->ForgetFrame();

		// =====================================================================
		// 5. Transparent objects (same render path, blended over opaque + skybox)
		// =====================================================================
		if (pathReady)
		{
			m_ActivePath->ExecuteTransparent(passData);
		}

		// =====================================================================
		// 6. Stencil Outlines (rendered into HDR framebuffer)
		// =====================================================================
		RenderStencilOutline(scene, camera, renderer);

		// Unbind HDR framebuffer
		m_HDRFramebuffer->Unbind();

		// =====================================================================
		// 7. Post-Processing (Bloom -> Tone Mapping -> to screen)
		// =====================================================================
		if (m_PostProcess && m_PostProcess->IsValid() && m_HDRColorTexture)
		{
			m_PostProcess->Process(m_HDRColorTexture, renderer, m_Width, m_Height);
		}

		// Re-enable depth test (post-processing disables it)
		renderer.EnableDepthTest();
	}

	void SceneRenderer::SetRenderPath(RenderPathType type)
	{
		if (m_CurrentPathType == type && m_ActivePath)
			return;

		if (m_ActivePath)
			m_ActivePath->OnDetach();

		switch (type)
		{
		case RenderPathType::Forward:
			m_ActivePath = std::make_unique<ForwardRenderPath>();
			break;
		case RenderPathType::ForwardPlus:
			m_ActivePath = std::make_unique<ForwardPlusRenderPath>();
			break;
		case RenderPathType::Deferred:
			m_ActivePath = std::make_unique<DeferredRenderPath>();
			break;
		}

		m_ActivePath->OnAttach(m_Width, m_Height);

		// A path whose shaders failed to load would draw nothing (Chapter 46)
		if (!m_ActivePath->IsValid() && type != RenderPathType::Forward)
		{
			VP_CORE_WARN("{} is not available, falling back to Forward", m_ActivePath->GetName());
			m_ActivePath = std::make_unique<ForwardRenderPath>();
			m_ActivePath->OnAttach(m_Width, m_Height);
			type = RenderPathType::Forward;
		}

		m_CurrentPathType = type;
		VP_CORE_INFO("Render path switched to: {}", m_ActivePath->GetName());
	}

	const char* SceneRenderer::GetRenderPathName() const
	{
		return m_ActivePath ? m_ActivePath->GetName() : "None";
	}

	void SceneRenderer::OnResize(int width, int height)
	{
		if (width <= 0 || height <= 0) return;

		int oldWidth = m_Width;
		int oldHeight = m_Height;

		m_Width = width;
		m_Height = height;

		// Recreate HDR framebuffer
		auto oldFB = m_HDRFramebuffer;
		auto oldColor = m_HDRColorTexture;
		auto oldDepth = m_HDRDepthTexture;

		CreateHDRFramebuffer(width, height);

		if (!m_HDREnabled)
		{
			// Restore old resources and dimensions on failure
			m_HDRFramebuffer = oldFB;
			m_HDRColorTexture = oldColor;
			m_HDRDepthTexture = oldDepth;
			m_HDREnabled = (m_HDRFramebuffer != nullptr);
			m_Width = oldWidth;
			m_Height = oldHeight;
			return;
		}

		// Resize prepass: it must follow the new HDR depth texture (Chapter 45)
		if (m_DepthPrepass)
			m_DepthPrepass->OnResize(width, height, m_HDRDepthTexture);

		// Resize ambient occlusion (Chapter 48)
		if (m_SSAO)
			m_SSAO->OnResize(width, height);

		// Resize screen-space reflections (Chapter 49)
		if (m_SSR)
			m_SSR->OnResize(width, height);

		// Resize render path
		if (m_ActivePath)
			m_ActivePath->OnResize(width, height);

		// Resize post-processing
		if (m_PostProcess)
			m_PostProcess->OnResize(width, height);
	}

	void SceneRenderer::OnImGuiDebug()
	{
		if (m_ActivePath)
			m_ActivePath->OnImGuiDebug();
	}

	void SceneRenderer::SetIBLMaps(std::shared_ptr<Texture> irradiance,
	                               std::shared_ptr<Texture> prefiltered,
	                               std::shared_ptr<Texture> brdfLut)
	{
		m_IrradianceMap = irradiance;
		m_PrefilteredMap = prefiltered;
		m_BRDFLut = brdfLut;
	}

	void SceneRenderer::SetDirectionalLight(const DirectionalLight& light)
	{
		m_LightManager->SetDirectionalLight(light);
	}

	void SceneRenderer::AddPointLight(const PointLight& light)
	{
		m_LightManager->AddPointLight(light);
	}

	void SceneRenderer::ClearPointLights()
	{
		m_LightManager->ClearPointLights();
	}

	void SceneRenderer::SetClearColor(const float color[4])
	{
		std::copy(color, color + 4, m_ClearColor);
	}

	void SceneRenderer::CreateHDRFramebuffer(int width, int height)
	{
		m_HDRColorTexture = std::make_shared<Texture>(
			width, height, GL_RGB16F, GL_RGB, GL_FLOAT
		);

		m_HDRDepthTexture = std::make_shared<Texture>(
			width, height, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8
		);

		m_HDRFramebuffer = std::make_shared<Framebuffer>(width, height);
		m_HDRFramebuffer->AttachColorTexture(m_HDRColorTexture, 0);
		m_HDRFramebuffer->AttachDepthStencilTexture(m_HDRDepthTexture);

		if (!m_HDRFramebuffer->IsComplete())
		{
			VP_CORE_ERROR("SceneRenderer: HDR Framebuffer not complete!");
			m_HDREnabled = false;
			return;
		}

		m_HDREnabled = true;
	}

	void SceneRenderer::RenderStencilOutline(Scene& scene, Camera& camera, Renderer& renderer)
	{
		if (!m_EnableOutlines || !m_OutlineShader) return;
		if (m_SelectedObject < 0 || m_SelectedObject >= static_cast<int>(scene.Size())) return;

		auto& obj = scene[static_cast<size_t>(m_SelectedObject)];
		if (!obj.Active || !obj.MeshPtr) return;

		// Instanced objects get no outline: both passes place the mesh with u_Model, but an instanced
		// object's transforms live in its instance buffer, so we would outline a mesh that is not there
		if (obj.InstanceCount > 0) return;

		// Pass 1: Fill stencil buffer only. The object is already on screen, so color and depth stay untouched
		renderer.ClearStencil();
		renderer.EnableStencilTest();
		renderer.SetStencilFunc(GL_ALWAYS, 1, 0xFF);
		renderer.SetStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
		renderer.SetStencilMask(0xFF);
		renderer.SetDepthFunc(GL_LEQUAL);
		renderer.SetColorMask(false);
		renderer.SetDepthMask(false);

		// Same shader as the main pass, so the depth values match exactly and GL_LEQUAL passes.
		// Only the matrices matter: the color it computes is masked out
		if (m_PBRMaterial)
		{
			auto shader = m_PBRMaterial->GetShader();
			shader->Bind();
			shader->SetMatrix4fv("u_View", camera.GetViewMatrix());
			shader->SetMatrix4fv("u_Projection", camera.GetProjectionMatrix());
			shader->SetMatrix4fv("u_Model", obj.ObjectTransform.GetModelMatrix());

			obj.MeshPtr->Bind();
			renderer.Draw(obj.MeshPtr->GetVertexArray(), obj.MeshPtr->GetIndexBuffer(), *shader);
		}

		renderer.SetColorMask(true);
		renderer.SetDepthFunc(GL_LESS);

		// Pass 2: Render scaled-up outline where stencil != 1 (blended, the outline color has an alpha)
		renderer.SetStencilFunc(GL_NOTEQUAL, 1, 0xFF);
		renderer.SetStencilMask(0x00);
		renderer.EnableBlending();
		renderer.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		m_OutlineShader->Bind();
		m_OutlineShader->SetMatrix4fv("u_View", camera.GetViewMatrix());
		m_OutlineShader->SetMatrix4fv("u_Projection", camera.GetProjectionMatrix());
		m_OutlineShader->SetVec4("u_OutlineColor", m_OutlineColor);

		glm::mat4 scaledModel = glm::scale(
			obj.ObjectTransform.GetModelMatrix(),
			glm::vec3(m_OutlineScale)
		);
		m_OutlineShader->SetMatrix4fv("u_Model", scaledModel);

		obj.MeshPtr->Bind();
		renderer.Draw(obj.MeshPtr->GetVertexArray(), obj.MeshPtr->GetIndexBuffer(), *m_OutlineShader);

		// Restore state
		renderer.DisableBlending();
		renderer.SetDepthMask(true);
		renderer.SetStencilMask(0xFF);
		renderer.DisableStencilTest();
	}
}
