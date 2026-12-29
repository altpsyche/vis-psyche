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
// Chapter 67: Draws a list of views. What belongs to one picture is in the view, and the comparison is gone.
// Chapter 71: SelectionPass replaces the outline from the stencil buffer, and answers what is at a pixel.
// Chapter 71b: Draws the grid and the icons of a view.
// Chapter 71c: Leaves out what a view hides, and counts what it draws.

#pragma once

#include "VizEngine/Core.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "RenderPassData.h"
#include <entt/entity/entity.hpp>
#include <array>
#include <memory>
#include <vector>

namespace VizEngine
{
	class RenderPath;
	class ShadowPass;
	class DebugLinePass;
	class GridPass;
	class IconPass;
	class DepthNormalPrepass;
	class SSAOEffect;
	class SSREffect;
	class SelectionPass;
	class PostProcessPipeline;
	class LightManager;
	class GPUTimer;
	class CPUTimer;
	class Frustum;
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
	struct RenderView;

	/**
	 * SceneRenderer orchestrates the full rendering pipeline:
	 *   0. Lights and sky, and the lists of visible objects of all views (Chapter 62)
	 *   1. Shadow pass
	 * And then for each view (Chapter 67):
	 *   2. Depth/normal prepass (when the path or the application asks for it)
	 *   3. Main render path (Forward / Forward+ / Deferred), including SSAO and SSR before the lighting
	 *   4. Skybox, then store the color for the SSR of the next frame
	 *   5. Transparent objects
	 *   6. Post-processing (Bloom -> Tone Mapping -> Color Grading)
	 *   7. The grid (Chapter 71b), and the outline of the selected entities (Chapter 71)
	 *   8. Debug lines (Chapter 61) and icons (Chapter 71b)
	 *
	 * The engine has one and calls Render() in each frame, see Engine::GetSceneRenderer()
	 * (Chapter 65b). It works without any setup.
	 */
	class VizEngine_API SceneRenderer
	{
	public:
		SceneRenderer();
		~SceneRenderer();
		SceneRenderer(SceneRenderer&&) noexcept;
		SceneRenderer& operator=(SceneRenderer&&) noexcept;

		/**
		 * Execute the full rendering pipeline for one frame.
		 * @param views The pictures to draw. One without a camera is left out. The last one leaves its target
		 *              bound, so the window belongs at the end (Chapter 67)
		 */
		void Render(Scene& scene, const std::vector<RenderView*>& views, Renderer& renderer);

		/**
		 * Switch the active rendering path at runtime.
		 */
		void SetRenderPath(RenderPathType type);
		RenderPathType GetRenderPathType() const { return m_CurrentPathType; }
		const char* GetRenderPathName(const RenderView& view);  // Chapter 67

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
		 * Render path-specific debug UI.
		 */
		void OnImGuiDebug(const RenderView& view);

		// =====================================================================
		// Setters for resources and switches. The shaders are there from the start (Chapter 65b), so an
		// application calls SetPBRMaterial() or SetInstancedShader() only to replace one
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

		// In the last frame. The switch alone is not enough, the scene also needs a sky (Chapter 58b)
		bool IsUsingIBL() const { return m_IsUsingIBL; }

		// Game time in seconds. Without it, the stars do not twinkle (Chapter 63)
		void SetTime(double seconds) { m_Time = seconds; }

		// Lights of the last frame. To change a light, change its components in the scene (Chapter 52)
		LightManager* GetLightManager() { return m_LightManager.get(); }
		const LightManager* GetLightManager() const { return m_LightManager.get(); }  // Chapter 61

		// Outlines (Chapter 71). Colors and width are in SelectionPass::Look
		void SetEnableOutlines(bool enable) { m_EnableOutlines = enable; }
		bool GetEnableOutlines() const { return m_EnableOutlines; }
		SelectionPass* GetSelection() { return m_Selection.get(); }

		// Instancing (Chapter 35)
		void SetInstancedShader(std::shared_ptr<Shader> shader) { m_InstancedShader = shader; }

		// Post-processing access
		PostProcessPipeline* GetPostProcess() { return m_PostProcess.get(); }

		// Shadow pass access
		ShadowPass* GetShadowPass() { return m_ShadowPass.get(); }
		const ShadowPass* GetShadowPass() const { return m_ShadowPass.get(); }  // Chapter 61

		// Debug lines (Chapter 61). What they show comes from DebugDraw
		DebugLinePass* GetDebugLines() { return m_DebugLines.get(); }

		// Icons (Chapter 71b). Which ones is in RenderView::Icons, their image and size in IconPass::Look
		IconPass* GetIcons() { return m_Icons.get(); }

		// Frustum culling (Chapter 62)
		void SetEnableCulling(bool enable) { m_EnableCulling = enable; }
		bool GetEnableCulling() const { return m_EnableCulling; }

		// In the last frame, without instanced objects
		size_t GetObjectCount() const { return m_ObjectCount; }
		size_t GetShadowCasterCount() const { return m_ShadowCasters.size(); }
		const DrawCount& GetShadowDrawn() const { return m_ShadowDrawn; }  // For all views together (Chapter 71c)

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

		// GPU times of what all views share: shadows and the computed sky. The rest is in RenderView::Timer (Chapter 67)
		const GPUTimer* GetTimer() const { return m_Timer.get(); }

	private:
		/**
		 * Everything after the shadow pass, for one view (Chapter 67).
		 */
		void RenderPicture(RenderView& view, Scene& scene, Renderer& renderer, const ShadowData& shadowData,
			const Environment& environment, const PostProcessing& look);

		/**
		 * All objects with a mesh whose box is at least partly inside (Chapter 62).
		 */
		std::vector<entt::entity> CollectVisible(const Scene& scene, const Frustum& frustum);

		/**
		 * The lists of a view, without what it hides (Chapter 71c).
		 */
		void CollectObjects(RenderView& view, const Scene& scene, const Frustum& frustum);

		void DrawCullingShapes(const RenderView& view, const Scene& scene, const Frustum& frustum) const;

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
		 * Get a path that works, and create it the first time. Changes the type to Forward if the
		 * wanted path does not load.
		 */
		RenderPath& GetPath(RenderPathType& type);
		RenderPath& GetPath(const RenderView& view);  // Chapter 67

		// Rendering pipeline components
		std::array<std::unique_ptr<RenderPath>, 3> m_Paths;  // One per type, for all views (Chapter 67)
		std::unique_ptr<ShadowPass> m_ShadowPass;
		std::unique_ptr<DepthNormalPrepass> m_DepthPrepass;  // Chapter 45
		bool m_EnableDepthPrepass = false;
		std::unique_ptr<SSAOEffect> m_SSAO;                  // Chapter 48
		bool m_EnableSSAO = true;
		std::unique_ptr<SSREffect> m_SSR;                    // Chapter 49
		bool m_EnableSSR = true;
		std::unique_ptr<PostProcessPipeline> m_PostProcess;
		std::unique_ptr<DebugLinePass> m_DebugLines;         // Chapter 61
		std::unique_ptr<GridPass> m_Grid;                    // Chapter 71b
		std::unique_ptr<IconPass> m_Icons;

		// Culling (Chapter 62). The list is made again in each frame
		std::vector<entt::entity> m_ShadowCasters;   // In the box of the sun
		size_t m_ObjectCount = 0;
		DrawCount m_ShadowDrawn;                     // Chapter 71c
		bool m_EnableCulling = true;
		CPUTimer* m_CPUTimer = nullptr;

		RenderPathType m_CurrentPathType = RenderPathType::ForwardPlus;  // Chapter 50
		std::unique_ptr<GPUTimer> m_Timer;                             // Chapter 50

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

		// Outlines and clicks (Chapter 71)
		std::unique_ptr<SelectionPass> m_Selection;
		bool m_EnableOutlines = true;

		// Instancing
		std::shared_ptr<Shader> m_InstancedShader;
	};
}
