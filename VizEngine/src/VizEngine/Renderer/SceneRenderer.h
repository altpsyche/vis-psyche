// VizEngine/src/VizEngine/Renderer/SceneRenderer.h
// Chapter 43: Central orchestrator for the rendering pipeline.
// Composes shadow pass, render path, and post-processing into a single Render() call.
// Chapter 44: Light ownership moved to LightManager (SSBO-backed, no fixed light cap).
// Chapter 45: Optional depth/normal prepass before the main render path.
// Chapter 46: The render path can be changed while the program runs.
// Chapter 48: Owns the SSAO effect. The render paths run it when their depth and normals are ready.
// Chapter 49: Owns the SSR effect too, and stores the lit scene for its next frame.
// Chapter 50: Can draw two render paths next to each other, and measures the passes of both.
// Chapter 51: The selected object is an entity instead of an index.
// Chapter 52: The lights come from the scene.
// Chapter 55b: Takes the graphics settings of the user.
// Chapter 58b: The sky and the post-processing come from the scene. Owns the skybox and the BRDF table.
// Chapter 58c: Owns the computed sky, which also decides about the color of the sunlight.
// Chapter 61: Draws the debug lines on top of the finished picture.
// Chapter 62: Leaves out the objects that the camera or the sun does not see.
// Chapter 63: Gets the time of the game, for everything that moves in a shader.
// Chapter 65: Can leave out normal maps, and forget the last frame.
// Chapter 65b: Loads its own shaders. The engine owns the one for the window.
// Chapter 66e: Can be moved, so that the engine can exchange its contents.

#pragma once

#include "VizEngine/Core.h"
#include "RenderPassData.h"
#include <entt/entity/entity.hpp>
#include <memory>
#include <vector>

namespace VizEngine
{
	class RenderPath;
	class ShadowPass;
	class DebugLinePass;
	class DepthNormalPrepass;
	class SSAOEffect;
	class SSREffect;
	class PostProcessPipeline;
	class LightManager;
	class GPUTimer;
	class CPUTimer;
	class Frustum;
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
	class SkyAtmosphere;
	struct GraphicsSettings;
	struct Environment;
	struct Atmosphere;
	struct PostProcessing;

	/**
	 * SceneRenderer orchestrates the full rendering pipeline:
	 *   0. Lights, and the lists of visible objects (Chapter 62)
	 *   1. Shadow pass (shared)
	 *   2. Depth/normal prepass (when the path or the application asks for it)
	 *   3. Main render path (Forward / Forward+ / Deferred), including SSAO and SSR before the lighting
	 *   4. Skybox, then store the color for the SSR of the next frame
	 *   5. Transparent objects
	 *   6. Stencil outlines
	 *   7. Post-processing (Bloom -> Tone Mapping -> Color Grading)
	 *   8. Debug lines (Chapter 61)
	 *
	 * The engine has one for the window and calls Render() in each frame, see Engine::GetSceneRenderer()
	 * (Chapter 65b). It works without any setup.
	 */
	class VizEngine_API SceneRenderer
	{
	public:
		SceneRenderer(int width, int height);
		~SceneRenderer();
		SceneRenderer(SceneRenderer&&) noexcept;
		SceneRenderer& operator=(SceneRenderer&&) noexcept;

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
		// Setters for resources and switches. The shaders are there from the start (Chapter 65b), so an
		// application calls SetPBRMaterial(), SetOutlineShader() or SetInstancedShader() only to replace one
		// =====================================================================

		void SetPBRMaterial(std::shared_ptr<PBRMaterial> material) { m_PBRMaterial = material; }

		// Switches for experiments. The sky itself is in the Environment of the scene (Chapter 58b)
		void SetUseIBL(bool use) { m_UseIBL = use; }
		void SetShowSkybox(bool show) { m_ShowSkybox = show; }
		bool GetUseIBL() const { return m_UseIBL; }
		bool GetShowSkybox() const { return m_ShowSkybox; }

		// Without them, all surfaces are as smooth as their triangles (Chapter 65)
		void SetEnableNormalMaps(bool enable) { m_EnableNormalMaps = enable; }
		bool GetEnableNormalMaps() const { return m_EnableNormalMaps; }

		// Call it when the picture jumps to something else. Otherwise the next one reflects the old one (Chapter 65)
		void ForgetLastFrame();

		// In the last frame. The switch alone is not enough, the scene also needs a sky (Chapter 58b)
		bool IsUsingIBL() const { return m_IsUsingIBL; }

		// Game time in seconds. Without it, the stars do not twinkle (Chapter 63)
		void SetTime(double seconds) { m_Time = seconds; }

		// Lights of the last frame. To change a light, change its components in the scene (Chapter 52)
		LightManager* GetLightManager() { return m_LightManager.get(); }
		const LightManager* GetLightManager() const { return m_LightManager.get(); }  // Chapter 61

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

		// Post-processing access
		PostProcessPipeline* GetPostProcess() { return m_PostProcess.get(); }

		// Shadow pass access
		ShadowPass* GetShadowPass() { return m_ShadowPass.get(); }
		const ShadowPass* GetShadowPass() const { return m_ShadowPass.get(); }  // Chapter 61

		// Debug lines (Chapter 61). What they show comes from DebugDraw
		DebugLinePass* GetDebugLines() { return m_DebugLines.get(); }

		// Frustum culling (Chapter 62)
		void SetEnableCulling(bool enable) { m_EnableCulling = enable; }
		bool GetEnableCulling() const { return m_EnableCulling; }

		// Keep testing against the view of this moment, while the camera moves on. Shows what is left out
		void SetFreezeCulling(bool freeze) { m_FreezeCulling = freeze; }
		bool GetFreezeCulling() const { return m_FreezeCulling; }

		// Boxes of all objects: green in the list of the camera, red outside of it
		void SetShowObjectBoxes(bool show) { m_ShowObjectBoxes = show; }
		bool GetShowObjectBoxes() const { return m_ShowObjectBoxes; }

		// In the last frame, without instanced objects
		size_t GetObjectCount() const { return m_ObjectCount; }
		size_t GetVisibleCount() const { return m_VisibleObjects.size(); }
		size_t GetShadowCasterCount() const { return m_ShadowCasters.size(); }

		// The timer of the engine. May be null
		void SetCPUTimer(CPUTimer* timer) { m_CPUTimer = timer; }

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
		void RenderSide(const Side& side, Scene& scene, Camera& camera, Renderer& renderer, const ShadowData& shadowData,
			const Environment& environment, const PostProcessing& look);

		/**
		 * All objects with a mesh whose box is at least partly inside (Chapter 62).
		 */
		std::vector<entt::entity> CollectVisible(const Scene& scene, const Frustum& frustum);

		void DrawCullingShapes(const Scene& scene, const Frustum& frustum) const;

		/**
		 * The entity that decides how the picture looks, or entt::null (Chapter 58b).
		 */
		entt::entity FindEnvironment(const Scene& scene);

		/**
		 * Replace the sky of the environment by a computed one, and change the light of the sun
		 * to what arrives at the ground (Chapter 58c).
		 */
		void ApplyAtmosphere(const Atmosphere& atmosphere, Environment& environment, Renderer& renderer);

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
		std::unique_ptr<DebugLinePass> m_DebugLines;         // Chapter 61

		// Culling (Chapter 62). The lists are made again in each frame
		std::vector<entt::entity> m_VisibleObjects;  // In the view of the camera
		std::vector<entt::entity> m_ShadowCasters;   // In the box of the sun
		size_t m_ObjectCount = 0;
		glm::mat4 m_CullingView = glm::mat4(1.0f);   // View and projection of the camera. Frozen, it stays
		bool m_EnableCulling = true;
		bool m_FreezeCulling = false;
		bool m_ShowObjectBoxes = false;
		CPUTimer* m_CPUTimer = nullptr;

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

		// Shared rendering resources
		std::shared_ptr<PBRMaterial> m_PBRMaterial;
		std::shared_ptr<FullscreenQuad> m_FullscreenQuad;

		// IBL. The table does not depend on the sky, so one is enough (Chapter 58b)
		std::shared_ptr<Texture> m_BRDFLut;
		bool m_UseIBL = true;
		bool m_EnableNormalMaps = true;
		bool m_IsUsingIBL = false;

		// Lights (Chapter 44: owned by LightManager)
		std::unique_ptr<LightManager> m_LightManager;

		std::unique_ptr<Skybox> m_Skybox;  // Chapter 58b
		std::unique_ptr<SkyAtmosphere> m_SkyAtmosphere;  // Chapter 58c
		bool m_ShowSkybox = true;
		double m_Time = 0.0;               // Chapter 63
		size_t m_EnvironmentCount = 0;     // Active ones in the last frame

		// Stencil outlines
		std::shared_ptr<Shader> m_OutlineShader;
		bool m_EnableOutlines = true;
		glm::vec4 m_OutlineColor = glm::vec4(1.0f, 0.6f, 0.0f, 1.0f);
		float m_OutlineScale = 1.05f;
		entt::entity m_SelectedObject = entt::null;  // Chapter 51

		// Instancing
		std::shared_ptr<Shader> m_InstancedShader;

		int m_Width, m_Height;
	};
}
