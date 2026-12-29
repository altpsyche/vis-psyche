// VizEngine/src/VizEngine/Renderer/DebugLinePass.cpp

#include "DebugLinePass.h"
#include "DebugDraw.h"
#include "RenderView.h"
#include "VizEngine/OpenGL/Commons.h"
#include "VizEngine/OpenGL/Renderer.h"
#include "VizEngine/OpenGL/Shader.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Core/Camera.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>
#include <exception>

namespace VizEngine
{
	// The four corners of one line, as two triangles
	static const unsigned int s_Indices[] = { 0, 1, 2, 2, 1, 3 };

	DebugLinePass::DebugLinePass()
		: m_Indices(s_Indices, 6)
	{
		try
		{
			m_Shader = std::make_shared<Shader>("resources/shaders/debug_line.shader");
		}
		catch (const std::exception& e)
		{
			VP_CORE_ERROR("DebugLinePass: Debug lines stay invisible: {}", e.what());
		}
	}

	void DebugLinePass::Upload(const std::vector<RenderView*>& views, bool withShared)
	{
		// One buffer for all of them. It must not change between two pictures, because the GPU
		// may not have drawn the first one yet
		m_AllLines.clear();
		if (withShared)
			m_AllLines = DebugDraw::GetLines();
		m_SharedCount = static_cast<int>(m_AllLines.size());
		for (RenderView* view : views)
		{
			const auto& own = view->Lines.GetLines();
			view->FirstLine = static_cast<int>(m_AllLines.size());
			m_AllLines.insert(m_AllLines.end(), own.begin(), own.end());
		}
		if (!m_AllLines.empty())
			m_Lines.SetData(m_AllLines.data(), m_AllLines.size() * sizeof(DebugLine));
	}

	void DebugLinePass::Render(const RenderView& view, const Camera& camera, Renderer& renderer)
	{
		const int ownCount = static_cast<int>(view.Lines.GetLines().size());
		if (!m_Shader || m_SharedCount + ownCount == 0) return;

		const Texture& depth = *view.HDRDepth;
		m_Lines.Bind(2);  // 0 and 1 are the lights and the tiles
		depth.Bind(TextureSlots::Custom0);

		m_Shader->Bind();
		m_Shader->SetMatrix4fv("u_View", camera.GetViewMatrix());
		m_Shader->SetMatrix4fv("u_Projection", camera.GetProjectionMatrix());
		m_Shader->SetVec2("u_ScreenSize", glm::vec2(depth.GetWidth(), depth.GetHeight()));
		m_Shader->SetFloat("u_Width", m_Width);
		m_Shader->SetFloat("u_HiddenOpacity", m_HiddenOpacity);

		renderer.SetViewport(0, 0, depth.GetWidth(), depth.GetHeight());
		renderer.DisableDepthTest();     // The shader compares with the depth of the scene
		renderer.DisableFaceCulling();   // A line has no front
		renderer.EnableDepthClamp();     // Keep what is behind the far plane, such as the end of another camera's view
		renderer.EnableBlending();
		renderer.SetBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		Draw(0, m_SharedCount, renderer);
		Draw(view.FirstLine, ownCount, renderer);

		renderer.DisableBlending();
		renderer.DisableDepthClamp();
		renderer.EnableDepthTest();

		// The depth is an attachment of other passes
		glActiveTexture(GL_TEXTURE0 + TextureSlots::Custom0);
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	void DebugLinePass::Draw(int first, int count, Renderer& renderer)
	{
		if (count == 0) return;
		m_Shader->SetInt("u_First", first);
		renderer.DrawInstanced(m_VertexArray, m_Indices, *m_Shader, count);
	}
}
