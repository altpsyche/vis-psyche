// VizEngine/src/VizEngine/Renderer/ForwardPlusRenderPath.h
// Chapter 46: Forward rendering with tile-based light culling in a compute shader.
// Chapter 47: Culling takes any depth texture, so the deferred path can use it too.
// Chapter 50: The debug UI draws into the window of the caller.

#pragma once

#include "ForwardRenderPath.h"
#include <memory>

namespace VizEngine
{
	class ShaderStorageBuffer;

	/**
	 * Forward+ rendering path.
	 *
	 * A compute shader splits the screen into tiles and finds the point lights that reach each one.
	 * The lit shader then loops over the lights of its tile instead of all lights.
	 * Everything else is the forward path, and the image is the same.
	 *
	 * Without a depth prepass there is nothing to cull against, and the path shades like Forward.
	 */
	class VizEngine_API ForwardPlusRenderPath : public ForwardRenderPath
	{
	public:
		// Tile edge in pixels. Must match TILE_SIZE in light_culling.shader and defaultlit.shader
		static constexpr int TileSize = 16;

		ForwardPlusRenderPath();
		~ForwardPlusRenderPath() override;

		void OnAttach(int width, int height) override;
		void OnDetach() override;
		void Execute(const RenderPassData& data) override;
		void ExecuteTransparent(const RenderPassData& data) override;
		bool NeedsDepthPrepass() const override { return true; }
		void OnResize(int width, int height) override;
		void OnImGuiDebug() override;
		const char* GetName() const override { return "Forward+"; }
		RenderPathType GetType() const override { return RenderPathType::ForwardPlus; }

		// Color each pixel by the number of lights in its tile
		void SetShowHeatmap(bool show) { m_ShowHeatmap = show; }
		bool GetShowHeatmap() const { return m_ShowHeatmap; }

	protected:
		/**
		 * Fill the light list of every tile.
		 * @param depthTexture Finished depth of the opaque objects, may be null
		 * @return False when there is no depth to cull against
		 */
		bool CullLights(const RenderPassData& data, const std::shared_ptr<Texture>& depthTexture);

		/**
		 * Tell a shader that includes pbr_lighting.glsl to use the lists for opaque objects.
		 */
		void UploadTiles(Shader& shader);

		bool m_LightsCulled = false;  // This frame

	private:
		std::unique_ptr<Shader> m_CullingShader;
		std::unique_ptr<ShaderStorageBuffer> m_TileBuffer;

		int m_Width = 0;
		int m_Height = 0;
		int m_TileCountX = 0;
		int m_WordsPerTile = 0;       // 32 lights per word
		int m_TransparentOffset = 0;  // First word of the lists for transparent objects
		bool m_ShowHeatmap = false;
	};
}
