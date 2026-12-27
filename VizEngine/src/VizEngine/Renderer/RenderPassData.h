// VizEngine/src/VizEngine/Renderer/RenderPassData.h
// Chapter 43: Shared data structures for the multi-pass rendering pipeline.
// Chapter 44: Light data replaced with LightManager pointer (SSBO-backed).
// Chapter 47: The textures of the target framebuffer, for paths that build framebuffers of their own.
// Chapter 48: SSAO, which each path runs as soon as it has depth and normals.
// Chapter 49: SSR, at the same moment.
// Chapter 50: A timer, so that the paths can measure their passes.
// Chapter 62: The list of the objects in the view.
// Chapter 65: The switch for normal maps.
// Chapter 67: The view, where the passes find the textures that they draw into.

#pragma once

#include "VizEngine/Core.h"
#include "glm.hpp"
#include <entt/entity/entity.hpp>
#include <memory>
#include <vector>

namespace VizEngine
{
	class Scene;
	class Camera;
	class Renderer;
	class Framebuffer;
	class Texture;
	class Shader;
	class PBRMaterial;
	class Skybox;
	class FullscreenQuad;
	class LightManager;
	class SSAOEffect;
	class SSREffect;
	class GPUTimer;
	struct RenderView;

	/**
	 * Output from the shadow mapping pass.
	 */
	struct ShadowData
	{
		std::shared_ptr<Texture> ShadowMap;
		glm::mat4 LightSpaceMatrix = glm::mat4(1.0f);
		bool Valid = false;
	};

	/**
	 * Output from the depth/normal prepass (Chapter 45).
	 * DepthTexture is also the depth attachment of TargetFramebuffer.
	 */
	struct PrepassOutput
	{
		std::shared_ptr<Texture> DepthTexture;
		std::shared_ptr<Texture> NormalTexture;
		bool Valid = false;
	};

	/**
	 * Render path type enumeration for runtime switching.
	 */
	enum class RenderPathType
	{
		Forward,
		ForwardPlus,
		Deferred
	};

	/**
	 * All data needed by a render path to execute its main pass.
	 * Passed by the SceneRenderer orchestrator to the active RenderPath.
	 */
	struct RenderPassData
	{
		// Scene data
		Scene* ScenePtr = nullptr;
		Camera* CameraPtr = nullptr;
		Renderer* RendererPtr = nullptr;

		// What belongs to this picture (Chapter 67)
		RenderView* View = nullptr;

		// The objects in the view of the camera, all with a mesh. Without the instanced ones (Chapter 62)
		const std::vector<entt::entity>* VisibleObjects = nullptr;

		// Shared resources
		ShadowData Shadow;
		PrepassOutput* Prepass = nullptr;  // Null when no prepass ran this frame (Chapter 45)

		// Target framebuffer for HDR output
		std::shared_ptr<Framebuffer> TargetFramebuffer;
		std::shared_ptr<Texture> TargetColor;         // Its color attachment (Chapter 47)
		std::shared_ptr<Texture> TargetDepthStencil;  // Its depth-stencil attachment (Chapter 47)

		// Shared rendering resources
		std::shared_ptr<PBRMaterial> Material;
		std::shared_ptr<Shader> InstancedShader;      // For instanced objects (Chapter 35)
		std::shared_ptr<FullscreenQuad> Quad;

		// IBL resources
		std::shared_ptr<Texture> IrradianceMap;
		std::shared_ptr<Texture> PrefilteredMap;
		std::shared_ptr<Texture> BRDFLut;
		bool UseIBL = false;
		float IBLIntensity = 0.3f;

		// Light data — LightManager owns lights + SSBO (Chapter 44).
		// Upload() and Bind() called by SceneRenderer before Execute().
		LightManager* Lights = nullptr;

		// Ambient occlusion (Chapter 48). Null when it is switched off
		SSAOEffect* SSAO = nullptr;

		// Screen-space reflections (Chapter 49). Null when they are switched off
		SSREffect* SSR = nullptr;

		// False: draw as if no material had a normal map (Chapter 65)
		bool UseNormalMaps = true;

		// Measures the passes (Chapter 50). May be null
		GPUTimer* Timer = nullptr;

		// Lower hemisphere fallback
		glm::vec3 LowerHemisphereColor = glm::vec3(0.15f, 0.15f, 0.2f);
		float LowerHemisphereIntensity = 0.5f;

		// Clear color
		float ClearColor[4] = { 0.1f, 0.1f, 0.15f, 1.0f };
	};
}
