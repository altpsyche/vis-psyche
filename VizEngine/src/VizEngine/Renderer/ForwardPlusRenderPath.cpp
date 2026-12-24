// VizEngine/src/VizEngine/Renderer/ForwardPlusRenderPath.cpp

#include "ForwardPlusRenderPath.h"
#include "LightManager.h"
#include "PBRMaterial.h"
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

	void ForwardPlusRenderPath::OnAttach(int width, int height)
	{
		m_Width = width;
		m_Height = height;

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

		m_TileBuffer = std::make_unique<ShaderStorageBuffer>();
		m_IsValid = true;
		VP_CORE_INFO("ForwardPlusRenderPath attached");
	}

	void ForwardPlusRenderPath::OnDetach()
	{
		m_CullingShader.reset();
		m_TileBuffer.reset();
		m_IsValid = false;
		VP_CORE_INFO("ForwardPlusRenderPath detached");
	}

	void ForwardPlusRenderPath::OnResize(int width, int height)
	{
		// The tile buffer follows in the next CullLights()
		m_Width = width;
		m_Height = height;
	}

	void ForwardPlusRenderPath::Execute(const RenderPassData& data)
	{
		if (!data.CameraPtr || !data.RendererPtr || !data.Material) return;

		const bool hasPrepass = data.Prepass && data.Prepass->Valid;
		m_LightsCulled = CullLights(data, hasPrepass ? data.Prepass->DepthTexture : nullptr);

		auto shader = data.Material->GetShader();
		shader->Bind();
		UploadTiles(*shader);

		ForwardRenderPath::Execute(data);
	}

	void ForwardPlusRenderPath::UploadTiles(Shader& shader)
	{
		shader.SetBool("u_UseLightTiles", m_LightsCulled);
		if (m_LightsCulled)
		{
			m_TileBuffer->Bind(kTileBufferBinding);
			shader.SetInt("u_TileCountX", m_TileCountX);
			shader.SetInt("u_WordsPerTile", m_WordsPerTile);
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
		shader->SetInt("u_TileListOffset", m_TransparentOffset);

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
		const int tileCountY = (m_Height + TileSize - 1) / TileSize;
		m_TileCountX = (m_Width + TileSize - 1) / TileSize;
		m_WordsPerTile = std::max((lightCount + 31) / 32, 1);
		m_TransparentOffset = m_TileCountX * tileCountY * m_WordsPerTile;

		// Two lists per tile: opaque and transparent
		m_TileBuffer->Reserve(static_cast<size_t>(m_TransparentOffset) * 2 * sizeof(unsigned int));

		const glm::mat4& projection = data.CameraPtr->GetProjectionMatrix();

		m_CullingShader->Bind();
		m_CullingShader->SetMatrix4fv("u_View", data.CameraPtr->GetViewMatrix());
		m_CullingShader->SetMatrix4fv("u_Projection", projection);
		m_CullingShader->SetMatrix4fv("u_InvProjection", glm::inverse(projection));
		m_CullingShader->SetInt("u_PointLightCount", lightCount);
		m_CullingShader->SetInt("u_WordsPerTile", m_WordsPerTile);
		m_CullingShader->SetInt("u_TransparentOffset", m_TransparentOffset);

		// The lights are still bound to binding 0 by SceneRenderer
		m_TileBuffer->Bind(kTileBufferBinding);
		depthTexture->Bind(TextureSlots::Custom0);

		data.RendererPtr->Dispatch(*m_CullingShader, m_TileCountX, tileCountY, 1);

		// The fragment shader must not read the lists before the compute shader has written them
		data.RendererPtr->IssueMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

		// This depth texture is attached to the framebuffer of the main pass, so take it off the texture unit
		depthTexture->Unbind();
		return true;
	}

	void ForwardPlusRenderPath::OnImGuiDebug()
	{
		ImGui::Text("Tiles: %d x %d", m_TileCountX, (m_Height + TileSize - 1) / TileSize);
		ImGui::Text("Tile lists: %.1f KB", m_TransparentOffset * 2 * sizeof(unsigned int) / 1024.0f);
		ImGui::Checkbox("Light Heatmap", &m_ShowHeatmap);
		if (m_ShowHeatmap)
			ImGui::Text("Blue: 1 light, green: 16, red: 32 or more");
	}
}
