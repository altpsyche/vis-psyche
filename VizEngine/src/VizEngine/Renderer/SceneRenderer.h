// VizEngine/src/VizEngine/Renderer/SceneRenderer.h
// Chapter 43: Central orchestrator for the rendering pipeline.
// Composes shadow pass, render path, and post-processing into a single Render() call.
// Chapter 44: Light ownership moved to LightManager (SSBO-backed, no fixed light cap).
// Chapter 45: Optional depth/normal prepass before the main render path.
// Chapter 48: Owns the SSAO effect. The render paths run it when their depth and normals are ready.
// Chapter 49: Owns the SSR effect too, and stores the lit scene for its next frame.
// Chapter 50: Can draw two render paths next to each other, and measures the passes of both.
// Chapter 51: The selected object is an entity instead of an index.
// Chapter 52: The lights come from the scene.
// Chapter 55b: Takes the graphics settings of the user.

#pragma once

#include "VizEngine/Core.h"
#include "RenderPassData.h"
#include <entt/entity/entity.hpp>
#include <memory>

namespace VizEngine
{
	class RenderPath;
	class ShadowPass;
	class DepthNormalPrepass;
	class SSAOEffect;
	class SSREffect;
	class PostProcessPipeline;
	class LightManager;
	class GPUTimer;
	struct ScreenRegion;
	class Scene;
	class Camera;
	class Renderer;
	class Shader;
	class Texture;
	class Framebuffer;
	class FullscreenQuad;
	class PBRMaterial;
	class Skybox;
	struct GraphicsSettings;

	/**
	 * SceneRenderer orchestrates the full rendering pipeline:
	 *   1. Shadow pass (shared)
	 *   2. Depth/normal prepass (when the path or the application asks for it)
	 *   3. Main render path (Forward / Forward+ / Deferred), including SSAO and SSR before the lighting
	 *   4. Skybox, then store the color for the SSR of the next frame
	 *   5. Transparent objects
	 *   6. Stencil outlines
	 *   7. Post-processing (Bloom -> Tone Mapping -> Color Grading)
	 *
	 * SandboxApp creates a SceneRenderer and calls Render() each frame,
	 * reducing the application to scene setup and UI code.
	 */
	class VizEngine_API SceneRenderer
	{
	public:
		SceneRenderer(int width, int height);
		~SceneRenderer();

		/**
		 * Execute the full rendering pipeline for one frame.
		 */
		void Render(Scene& scene, Camera& camera, Renderer& renderer);

		/**
		 * Switch the active rendering path at runtime.
		 */
		void SetRenderPath(RenderPathType type);
		RenderPathType GetRenderPathType() const { return m_CurrentPathType; }
		const char* GetRenderPathName() const;

		/**
		 * Use the graphics settings of the user (Chapter 55b). Call it at the start and when they change.
		 * The setters below stay free for experiments, which nobody saves.
		 */
		void ApplyGraphics(const GraphicsSettings& settings);

		/**
		 * False if a setter, or a path that does not load, has changed one of the values since then.
		 */
		bool UsesGraphics(const GraphicsSettings& settings) const;

		/**
		 * Handle window resize.
		 */
		void OnResize(int width, int height);

		/**
		 * Render path-specific debug UI.
		 */
		void OnImGuiDebug();

		// =====================================================================
		// External resource setters (called by SandboxApp during OnCreate)
		// =====================================================================

		void SetPBRMaterial(std::shared_ptr<PBRMaterial> material) { m_PBRMaterial = material; }

		// IBL
		void SetIBLMaps(std::shared_ptr<Texture> irradiance,
		                std::shared_ptr<Texture> prefiltered,
		                std::shared_ptr<Texture> brdfLut);
		void SetUseIBL(bool use) { m_UseIBL = use; }
		void SetIBLIntensity(float intensity) { m_IBLIntensity = intensity; }

		bool GetUseIBL() const { return m_UseIBL; }
		float GetIBLIntensity() const { return m_IBLIntensity; }

		// Lights of the last frame. To change a light, change its components in the scene (Chapter 52)
		LightManager* GetLightManager() { return m_LightManager.get(); }

		// Lower hemisphere
		void SetLowerHemisphereColor(const glm::vec3& color) { m_LowerHemisphereColor = color; }
		void SetLowerHemisphereIntensity(float intensity) { m_LowerHemisphereIntensity = intensity; }

		glm::vec3 GetLowerHemisphereColor() const { return m_LowerHemisphereColor; }
		float GetLowerHemisphereIntensity() const { return m_LowerHemisphereIntensity; }

		// Skybox
		void SetSkybox(Skybox* skybox) { m_Skybox = skybox; }
		void SetShowSkybox(bool show) { m_ShowSkybox = show; }
		bool GetShowSkybox() const { return m_ShowSkybox; }

		// Stencil outlines
		void SetOutlineShader(std::shared_ptr<Shader> shader) { m_OutlineShader = shader; }
		void SetEnableOutlines(bool enable) { m_EnableOutlines = enable; }
		void SetOutlineColor(const glm::vec4& color) { m_OutlineColor = color; }
		void SetOutlineScale(float scale) { m_OutlineScale = scale; }
		void SetSelectedObject(entt::entity entity) { m_SelectedObject = entity; }  // entt::null = none

		bool GetEnableOutlines() const { return m_EnableOutlines; }
		glm::vec4 GetOutlineColor() const { return m_OutlineColor; }
		float GetOutlineScale() const { return m_OutlineScale; }

		// Instancing (Chapter 35)
		void SetInstancedShader(std::shared_ptr<Shader> shader) { m_InstancedShader = shader; }

		// Clear color
		void SetClearColor(const float color[4]);
		const float* GetClearColor() const { return m_ClearColor; }

		// Post-processing access
		PostProcessPipeline* GetPostProcess() { return m_PostProcess.get(); }

		// Shadow pass access
		ShadowPass* GetShadowPass() { return m_ShadowPass.get(); }

		// Depth/normal prepass (Chapter 45). It always runs for a path that needs it;
		// this switch turns it on for the other paths too
		void SetEnableDepthPrepass(bool enable) { m_EnableDepthPrepass = enable; }
		bool GetEnableDepthPrepass() const { return m_EnableDepthPrepass; }
		DepthNormalPrepass* GetDepthPrepass() { return m_DepthPrepass.get(); }

		// Ambient occlusion (Chapter 48). For a path without a G-buffer it also turns the prepass on
		void SetEnableSSAO(bool enable) { m_EnableSSAO = enable; }
		bool GetEnableSSAO() const { return m_EnableSSAO; }
		SSAOEffect* GetSSAO() { return m_SSAO.get(); }

		// Screen-space reflections (Chapter 49). They replace a part of the IBL, so they need IBL,
		// and depth and normals like SSAO
		void SetEnableSSR(bool enable) { m_EnableSSR = enable; }
		bool GetEnableSSR() const { return m_EnableSSR; }
		SSREffect* GetSSR() { return m_SSR.get(); }

		// =====================================================================
		// Comparison (Chapter 50): one picture, side A left of the seam and side B right of it.
		// Everything above controls side A. Side B has its own path and its own switches for SSAO and SSR,
		// and shares all other settings. The whole frame is drawn once per side
		// =====================================================================

		void SetEnableComparison(bool enable);
		bool GetEnableComparison() const { return m_ComparePath != nullptr; }

		void SetComparePath(RenderPathType type);
		RenderPathType GetComparePathType() const { return m_ComparePathType; }
		const char* GetComparePathName() const;

		void SetCompareSSAO(bool enable) { m_CompareEnableSSAO = enable; }
		void SetCompareSSR(bool enable) { m_CompareEnableSSR = enable; }
		bool GetCompareSSAO() const { return m_CompareEnableSSAO; }
		bool GetCompareSSR() const { return m_CompareEnableSSR; }

		// 0 is the left edge of the window, 1 the right one
		void SetSeam(float seam) { m_Seam = glm::clamp(seam, 0.0f, 1.0f); }
		float GetSeam() const { return m_Seam; }

		// GPU times of each side. Side B has none while the comparison is off
		const GPUTimer* GetTimer() const { return m_Timer.get(); }
		const GPUTimer* GetCompareTimer() const { return m_CompareTimer.get(); }

		// HDR state
		std::shared_ptr<Texture> GetHDRColorTexture() const { return m_HDRColorTexture; }
		std::shared_ptr<Framebuffer> GetHDRFramebuffer() const { return m_HDRFramebuffer; }
		bool IsHDREnabled() const { return m_HDREnabled; }

	private:
		void CreateHDRFramebuffer(int width, int height);

		/**
		 * What differs between the two sides of a comparison (Chapter 50).
		 */
		struct Side
		{
			RenderPath* Path = nullptr;
			SSREffect* SSR = nullptr;
			bool EnableSSAO = true;
			bool EnableSSR = true;
			GPUTimer* Timer = nullptr;
			const ScreenRegion* Region = nullptr;  // Null for the whole window
		};

		/**
		 * Everything in a frame after the shadow pass, for one side.
		 */
		void RenderSide(const Side& side, Scene& scene, Camera& camera, Renderer& renderer, const ShadowData& shadowData);

		/**
		 * Create a path that works. Changes the type to Forward if the wanted path does not load.
		 */
		std::unique_ptr<RenderPath> CreatePath(RenderPathType& type) const;

		void RenderStencilOutline(Scene& scene, Camera& camera, Renderer& renderer);

		// Rendering pipeline components
		std::unique_ptr<RenderPath> m_ActivePath;
		std::unique_ptr<ShadowPass> m_ShadowPass;
		std::unique_ptr<DepthNormalPrepass> m_DepthPrepass;  // Chapter 45
		bool m_EnableDepthPrepass = false;
		std::unique_ptr<SSAOEffect> m_SSAO;                  // Chapter 48
		bool m_EnableSSAO = true;
		std::unique_ptr<SSREffect> m_SSR;                    // Chapter 49
		bool m_EnableSSR = true;
		std::unique_ptr<PostProcessPipeline> m_PostProcess;

		RenderPathType m_CurrentPathType = RenderPathType::ForwardPlus;  // Chapter 50
		std::unique_ptr<GPUTimer> m_Timer;                             // Chapter 50

		// Side B of the comparison (Chapter 50). The pointers are null while it is off
		std::unique_ptr<RenderPath> m_ComparePath;
		std::unique_ptr<SSREffect> m_CompareSSR;  // Its own, because it keeps the last frame
		std::unique_ptr<GPUTimer> m_CompareTimer;
		RenderPathType m_ComparePathType = RenderPathType::Forward;
		bool m_CompareEnableSSAO = true;
		bool m_CompareEnableSSR = true;
		float m_Seam = 0.5f;

		// HDR framebuffer (shared across all paths)
		std::shared_ptr<Framebuffer> m_HDRFramebuffer;
		std::shared_ptr<Texture> m_HDRColorTexture;
		std::shared_ptr<Texture> m_HDRDepthTexture;
		bool m_HDREnabled = true;

		// Shared rendering resources (set externally)
		std::shared_ptr<PBRMaterial> m_PBRMaterial;
		std::shared_ptr<FullscreenQuad> m_FullscreenQuad;

		// IBL
		std::shared_ptr<Texture> m_IrradianceMap;
		std::shared_ptr<Texture> m_PrefilteredMap;
		std::shared_ptr<Texture> m_BRDFLut;
		bool m_UseIBL = true;
		float m_IBLIntensity = 0.3f;

		// Lights (Chapter 44: owned by LightManager)
		std::unique_ptr<LightManager> m_LightManager;

		// Lower hemisphere
		glm::vec3 m_LowerHemisphereColor = glm::vec3(0.15f, 0.15f, 0.2f);
		float m_LowerHemisphereIntensity = 0.5f;

		// Skybox (pointer to SandboxApp-owned)
		Skybox* m_Skybox = nullptr;
		bool m_ShowSkybox = true;

		// Stencil outlines
		std::shared_ptr<Shader> m_OutlineShader;
		bool m_EnableOutlines = true;
		glm::vec4 m_OutlineColor = glm::vec4(1.0f, 0.6f, 0.0f, 1.0f);
		float m_OutlineScale = 1.05f;
		entt::entity m_SelectedObject = entt::null;  // Chapter 51

		// Instancing
		std::shared_ptr<Shader> m_InstancedShader;

		// Clear color
		float m_ClearColor[4] = { 0.1f, 0.1f, 0.15f, 1.0f };

		int m_Width, m_Height;
	};
}
