// VizEngine/src/VizEngine/Renderer/IconPass.cpp

#include "IconPass.h"
#include "RenderView.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <algorithm>
#include <exception>

namespace VizEngine
{
	static_assert(sizeof(ViewIcon) == 48, "icon.glsl expects this size");

	static const unsigned int s_Corners[] = { 0, 1, 2, 2, 1, 3 };

	IconPass::IconPass()
		: m_Indices(s_Corners, 6)
	{
		try
		{
			m_Shader = std::make_shared<Shader>("resources/shaders/icon.shader");
			m_NumberShader = std::make_shared<Shader>("resources/shaders/icon_id.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("IconPass: Icons stay invisible: {}", e.what());
		}
	}

	void IconPass::Upload(const std::vector<RenderView*>& views)
	{
		m_AllIcons.clear();
		for (RenderView* view : views)
		{
			// The closest one last, on top of the others
			const glm::vec3 eye = view->ActiveCamera->GetPosition();
			std::sort(view->Icons.begin(), view->Icons.end(), [&](const ViewIcon& a, const ViewIcon& b)
			{
				return glm::distance(a.Position, eye) > glm::distance(b.Position, eye);
			});
			view->FirstIcon = static_cast<int>(m_AllIcons.size());
			m_AllIcons.insert(m_AllIcons.end(), view->Icons.begin(), view->Icons.end());
		}
		if (!m_AllIcons.empty())
			m_Icons.SetData(m_AllIcons.data(), m_AllIcons.size() * sizeof(ViewIcon));
	}

	bool IconPass::IsReady(const RenderView& view) const
	{
		return m_Shader && m_NumberShader && Look.Image && !view.Icons.empty();
	}

	void IconPass::Begin(Shader& shader, const RenderView& view, const Camera& camera)
	{
		m_Icons.Bind(3);  // 2 is the list of hits (Chapter 71)
		Look.Image->Bind(TextureSlots::Custom1);
		shader.Bind();
		shader.SetMatrix4fv("u_View", camera.GetViewMatrix());
		shader.SetMatrix4fv("u_Projection", camera.GetProjectionMatrix());
		shader.SetVec2("u_ScreenSize", glm::vec2(view.Width, view.Height));
		shader.SetFloat("u_Size", Look.Size);
	}

	void IconPass::Render(const RenderView& view, const Camera& camera, Renderer& renderer)
	{
		if (!IsReady(view)) return;
		Begin(*m_Shader, view, camera);
		m_Shader->SetInt("u_First", view.FirstIcon);
		m_Shader->SetFloat("u_HiddenOpacity", Look.HiddenOpacity);
		view.HDRDepth->Bind(TextureSlots::Custom0);

		renderer.SetViewport(0, 0, view.Width, view.Height);
		renderer.DisableDepthTest();  // The shader compares with the depth of the scene
		renderer.DisableFaceCulling();
		renderer.EnableBlending();
		renderer.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		renderer.DrawInstanced(m_VertexArray, m_Indices, *m_Shader, static_cast<int>(view.Icons.size()));
		renderer.DisableBlending();
		renderer.EnableDepthTest();
		view.HDRDepth->Unbind();  // It is an attachment of other passes
	}

	void IconPass::DrawNumber(const RenderView& view, size_t index, uint32_t number, bool listAll, const Camera& camera, Renderer& renderer)
	{
		if (!IsReady(view)) return;
		Begin(*m_NumberShader, view, camera);
		m_NumberShader->SetInt("u_First", view.FirstIcon + static_cast<int>(index));
		m_NumberShader->SetInt("u_Number", static_cast<int>(number));
		m_NumberShader->SetBool("u_ListAll", listAll);
		renderer.DisableFaceCulling();
		renderer.DrawInstanced(m_VertexArray, m_Indices, *m_NumberShader, 1);
	}
}
