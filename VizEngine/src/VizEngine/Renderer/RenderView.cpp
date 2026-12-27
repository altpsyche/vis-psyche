// VizEngine/src/VizEngine/Renderer/RenderView.cpp

#include "RenderView.h"
#include "VizEngine/OpenGL/Framebuffer.h"
#include "VizEngine/OpenGL/Texture.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>

namespace VizEngine
{
	RenderView::RenderView(const std::string& name, int width, int height, bool isWindow)
		: Name(name), IsWindow(isWindow), Width(width), Height(height)
	{
	}

	bool RenderView::Prepare()
	{
		if (Width <= 0 || Height <= 0) return false;  // Such as a minimized window
		if (HDRColor && HDRColor->GetWidth() == Width && HDRColor->GetHeight() == Height) return m_IsComplete;

		HDRColor = std::make_shared<Texture>(Width, Height, GL_RGB16F, GL_RGB, GL_FLOAT);
		HDRDepth = std::make_shared<Texture>(Width, Height, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8);
		HDRColor->SetName(Name + ": HDR color");
		HDRDepth->SetName(Name + ": HDR depth");

		HDRTarget = std::make_shared<Framebuffer>(Width, Height);
		HDRTarget->AttachColorTexture(HDRColor, 0);
		HDRTarget->AttachDepthStencilTexture(HDRDepth);
		HDRTarget->SetName(Name + ": HDR");
		m_IsComplete = HDRTarget->IsComplete();

		if (!IsWindow)
		{
			Picture = std::make_shared<Texture>(Width, Height, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
			Picture->SetName(Name + ": picture");
			PictureTarget = std::make_shared<Framebuffer>(Width, Height);
			PictureTarget->AttachColorTexture(Picture, 0);
			PictureTarget->SetName(Name + ": picture");
			m_IsComplete = m_IsComplete && PictureTarget->IsComplete();
		}
		HDRTarget->Unbind();

		if (!m_IsComplete)
			VP_CORE_ERROR("RenderView: The framebuffers of \"{}\" are not complete!", Name);
		return m_IsComplete;
	}
}
