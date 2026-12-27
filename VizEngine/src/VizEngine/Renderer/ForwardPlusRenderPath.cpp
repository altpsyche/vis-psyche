// VizEngine/src/VizEngine/Renderer/ForwardPlusRenderPath.cpp

#include "ForwardPlusRenderPath.h"
#include "LightManager.h"
#include "PBRMaterial.h"
#include "RenderView.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/GPUTimer.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/ShaderStorageBuffer.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Log.h"

#include "imgui.h"
#include <glad/glad.h>
#include <algorithm>
#include <exception>

namespace VizEngine
{
	// Binding 0 holds the lights (Chapter 44)
	static constexpr unsigned int kTileBufferBinding = 1;

	ForwardPlusRenderPath::ForwardPlusRenderPath() = default;
	ForwardPlusRenderPath::~ForwardPlusRenderPath() = default;

	void ForwardPlusRenderPath::OnAttach()
	{
		try
		{
			m_CullingShader = std::make_unique<Shader>("resources/shaders/light_culling.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("ForwardPlusRenderPath: Failed to load culling shader: {}", e.what());
			m_IsValid = false;
			return;
		}

		m_IsValid = true;
		VP_CORE_INFO("ForwardPlusRenderPath attached");
	}

	void ForwardPlusRenderPath::OnDetach()
	{
		m_CullingShader.reset();
		m_IsValid = false;
		VP_CORE_INFO("ForwardPlusRenderPath detached");
	}

	void ForwardPlusRenderPath::Execute(const RenderPassData& data)
	{
		if (!data.View || !data.CameraPtr || !data.RendererPtr || !data.Material) return;

		const bool hasPrepass = data.Prepass && data.Prepass->Valid;
		m_LightsCulled = CullLights(data, hasPrepass ? data.Prepass->DepthTexture : nullptr);

		auto shader = data.Material->GetShader();
		shader->Bind();
		UploadTiles(*shader, data.View->Tiles);

		ForwardRenderPath::Execute(data);
	}

	void ForwardPlusRenderPath::UploadTiles(Shader& shader, const LightTiles& tiles)
	{
		shader.SetBool("u_UseLightTiles", m_LightsCulled);
		if (m_LightsCulled)
		{
			tiles.Buffer->Bind(kTileBufferBinding);
			shader.SetInt("u_TileCountX", tiles.CountX);
			shader.SetInt("u_WordsPerTile", tiles.WordsPerTile);
			shader.SetInt("u_TileListOffset", 0);
			shader.SetBool("u_ShowLightHeatmap", m_ShowHeatmap);
		}
	}

	void ForwardPlusRenderPath::ExecuteTransparent(const RenderPassData& data)
	{
		if (!m_LightsCulled)
		{
			ForwardRenderPath::ExecuteTransparent(data);
			return;
		}

		auto shader = data.Material->GetShader();
		shader->Bind();
		shader->SetInt("u_TileListOffset", data.View->Tiles.TransparentOffset);

		ForwardRenderPath::ExecuteTransparent(data);

		// The material is shared. Whoever draws with it next (another path, an offscreen view)
		// has other tiles or none, so leave the shader in its plain forward state
		shader->Bind();
		shader->SetBool("u_UseLightTiles", false);
		shader->SetBool("u_ShowLightHeatmap", false);
		m_LightsCulled = false;
	}

	bool ForwardPlusRenderPath::CullLights(const RenderPassData& data, const std::shared_ptr<Texture>& depthTexture)
	{
		if (!data.Lights || !depthTexture) return false;

		GPUTimer::Scope scope(data.Timer, "Light culling");  // Chapter 50

		const int lightCount = data.Lights->GetPointLightCount();
		LightTiles& tiles = data.View->Tiles;  // Chapter 67
		tiles.CountX = (depthTexture->GetWidth() + TileSize - 1) / TileSize;
		tiles.CountY = (depthTexture->GetHeight() + TileSize - 1) / TileSize;
		tiles.WordsPerTile = std::max((lightCount + 31) / 32, 1);
		tiles.TransparentOffset = tiles.CountX * tiles.CountY * tiles.WordsPerTile;

		// Two lists per tile: opaque and transparent
		if (!tiles.Buffer)
			tiles.Buffer = std::make_shared<ShaderStorageBuffer>();
		tiles.Buffer->Reserve(static_cast<size_t>(tiles.TransparentOffset) * 2 * sizeof(unsigned int));

		const glm::mat4& projection = data.CameraPtr->GetProjectionMatrix();

		m_CullingShader->Bind();
		m_CullingShader->SetMatrix4fv("u_View", data.CameraPtr->GetViewMatrix());
		m_CullingShader->SetMatrix4fv("u_Projection", projection);
		m_CullingShader->SetMatrix4fv("u_InvProjection", glm::inverse(projection));
		m_CullingShader->SetInt("u_PointLightCount", lightCount);
		m_CullingShader->SetInt("u_WordsPerTile", tiles.WordsPerTile);
		m_CullingShader->SetInt("u_TransparentOffset", tiles.TransparentOffset);

		// The lights are still bound to binding 0 by SceneRenderer
		tiles.Buffer->Bind(kTileBufferBinding);
		depthTexture->Bind(TextureSlots::Custom0);

		data.RendererPtr->Dispatch(*m_CullingShader, tiles.CountX, tiles.CountY, 1);

		// The fragment shader must not read the lists before the compute shader has written them
		data.RendererPtr->IssueMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

		// This depth texture is attached to the framebuffer of the main pass, so take it off the texture unit
		depthTexture->Unbind();
		return true;
	}

	void ForwardPlusRenderPath::OnImGuiDebug(const RenderView& view)
	{
		ImGui::Text("Tiles: %d x %d", view.Tiles.CountX, view.Tiles.CountY);
		ImGui::Text("Tile lists: %.1f KB", view.Tiles.TransparentOffset * 2 * sizeof(unsigned int) / 1024.0f);
		ImGui::Checkbox("Light Heatmap", &m_ShowHeatmap);
		if (m_ShowHeatmap)
			ImGui::Text("Blue: 1 light, green: 16, red: 32 or more");
	}
}
