// VizEngine/src/VizEngine/Renderer/ForwardRenderPath.h
// Chapter 43: Forward rendering strategy (refactored from SandboxApp).
// Chapter 45: Uses the depth of the prepass when one ran.
// Chapter 47: Helpers are protected, the deferred path draws some objects forward.

#pragma once

#include "RenderPath.h"
#include <memory>

namespace VizEngine
{
	struct SceneObject;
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

	private:

		/**
		 * Render opaque and instanced scene objects.
		 */
		void RenderOpaqueObjects(const RenderPassData& data);

		/**
		 * Render a single object with PBR material.
		 */
		void RenderSingleObject(SceneObject& obj, const RenderPassData& data);

		/**
		 * Render an instanced object with the instanced shader.
		 */
		void RenderInstancedObject(SceneObject& obj, const RenderPassData& data);
	};
}
