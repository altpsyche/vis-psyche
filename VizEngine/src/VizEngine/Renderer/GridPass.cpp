// VizEngine/src/VizEngine/Renderer/GridPass.cpp

#include "GridPass.h"
#include "RenderView.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/FullscreenQuad.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <algorithm>
#include <exception>

namespace VizEngine
{
	GridPass::GridPass()
	{
		try
		{
			m_Shader = std::make_shared<Shader>("resources/shaders/grid.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("GridPass: The grid stays invisible: {}", e.what());
		}
	}

	void GridPass::Render(const RenderView& view, const Camera& camera, Renderer& renderer, FullscreenQuad& quad)
	{
		if (!m_Shader || !view.Grid) return;
		const GridLook& look = *view.Grid;
		view.HDRDepth->Bind(TextureSlots::Custom0);

		m_Shader->Bind();
		m_Shader->SetMatrix4fv("u_ViewProjection", camera.GetViewProjectionMatrix());
		m_Shader->SetMatrix4fv("u_InvViewProjection", glm::inverse(camera.GetViewProjectionMatrix()));
		m_Shader->SetVec3("u_Eye", camera.GetPosition());
		m_Shader->SetVec4("u_Color", glm::vec4(look.Color, look.Opacity));
		m_Shader->SetFloat("u_Step", std::max(look.Step, 0.001f));
		m_Shader->SetFloat("u_LinesPerStep", static_cast<float>(std::max(look.LinesPerStep, 2)));
		m_Shader->SetFloat("u_Height", look.Height);
		m_Shader->SetFloat("u_Distance", std::max(look.Distance, 1.0f));

		renderer.SetViewport(0, 0, view.Width, view.Height);
		renderer.DisableDepthTest();  // The shader compares with the depth of the scene
		renderer.EnableBlending();
		renderer.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		quad.Render();
		renderer.DisableBlending();
		renderer.EnableDepthTest();
		view.HDRDepth->Unbind();  // It is an attachment of other passes
	}
}
