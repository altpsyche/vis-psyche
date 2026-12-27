// VizEngine/src/VizEngine/Renderer/ForwardPlusRenderPath.h
// Chapter 46: Forward rendering with tile-based light culling in a compute shader.
// Chapter 47: Culling takes any depth texture, so the deferred path can use it too.
// Chapter 50: The debug UI draws into the window of the caller.
// Chapter 67: The tiles belong to a view.

#pragma once

#include "ForwardRenderPath.h"
#include <memory>

namespace VizEngine
{
	class ShaderStorageBuffer;

	/**
	 * The lights of each tile. Each view has its own (Chapter 67).
	 */
	struct LightTiles
	{
		std::shared_ptr<ShaderStorageBuffer> Buffer;
		int CountX = 0;
		int CountY = 0;
		int WordsPerTile = 0;       // 32 lights per word
		int TransparentOffset = 0;  // First word of the lists for transparent objects
	};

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

		void OnAttach() override;
		void OnDetach() override;
		void Execute(const RenderPassData& data) override;
		void ExecuteTransparent(const RenderPassData& data) override;
		bool NeedsDepthPrepass() const override { return true; }
		void OnImGuiDebug(const RenderView& view) override;
		const char* GetName() const override { return "Forward+"; }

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
		void UploadTiles(Shader& shader, const LightTiles& tiles);

		bool m_LightsCulled = false;  // This frame

	private:
		std::unique_ptr<Shader> m_CullingShader;
		bool m_ShowHeatmap = false;   // Color each pixel by the number of lights in its tile
	};
}
