// VizEngine/src/VizEngine/Renderer/ForwardRenderPath.h
// Chapter 43: Forward rendering strategy (refactored from SandboxApp).
// Chapter 45: Uses the depth of the prepass when one ran.
// Chapter 47: Helpers are protected, the deferred path draws some objects forward.
// Chapter 48: Runs SSAO and passes the result to the lighting shaders.
// Chapter 49: The same for SSR.
// Chapter 52: Draws a Transform and a MeshRenderer instead of a SceneObject.
// Chapter 53: Draws with the matrix of a WorldTransform.
// Chapter 58b: Lets go of the maps of an old sky.

#pragma once

#include "RenderPath.h"
#include <memory>

namespace VizEngine
{
	struct MeshRenderer;

	/**
	 * Traditional forward rendering path.
	 * Each object is fully shaded in a single pass with all lights.
	 * Simple and correct, but scales poorly with many lights.
	 */
	class VizEngine_API ForwardRenderPath : public RenderPath
	{
	public:
		ForwardRenderPath() = default;
		~ForwardRenderPath() override = default;

		void OnAttach(int width, int height) override;
		void OnDetach() override;
		void Execute(const RenderPassData& data) override;
		void ExecuteTransparent(const RenderPassData& data) override;
		bool NeedsDepthPrepass() const override { return false; }
		void OnResize(int width, int height) override;
		const char* GetName() const override { return "Forward"; }
		RenderPathType GetType() const override { return RenderPathType::Forward; }

	protected:
		/**
		 * Setup the default lit shader with camera, lights, shadows, and IBL.
		 */
		void SetupLighting(const RenderPassData& data);

		/**
		 * Set the uniforms of pbr_lighting.glsl that do not go through a material (Chapter 47).
		 */
		void UploadLighting(Shader& shader, const RenderPassData& data);

		/**
		 * Render all instanced objects (Chapter 47: split from RenderOpaqueObjects).
		 */
		void RenderInstancedObjects(const RenderPassData& data);

		/**
		 * Compute the ambient occlusion of this frame (Chapter 48). Call it before UploadLighting().
		 * Without SSAO, depth or normals there is none, and ambient light is not reduced.
		 */
		void ComputeAmbientOcclusion(const RenderPassData& data,
			const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals);

		/**
		 * Compute the screen-space reflections of this frame (Chapter 49). Call it before UploadLighting().
		 * Without them, surfaces reflect only the environment map.
		 */
		void ComputeReflections(const RenderPassData& data,
			const std::shared_ptr<Texture>& depth, const std::shared_ptr<Texture>& normals);

	private:
		/**
		 * Give the ambient occlusion of this frame to a shader.
		 */
		void UploadAmbientOcclusion(Shader& shader);

		std::shared_ptr<Texture> m_AmbientOcclusion;  // This frame, may be null
		std::shared_ptr<Texture> m_Reflections;       // The same

		/**
		 * Render opaque and instanced scene objects.
		 */
		void RenderOpaqueObjects(const RenderPassData& data);

		/**
		 * Render a single object with PBR material.
		 */
		void RenderSingleObject(const glm::mat4& model, const MeshRenderer& object, const RenderPassData& data);

		/**
		 * Render an instanced object with the instanced shader.
		 */
		void RenderInstancedObject(const MeshRenderer& object, int count, const RenderPassData& data);
	};
}
