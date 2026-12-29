// VizEngine/src/VizEngine/OpenGL/Framebuffer.cpp

#include "Framebuffer.h"
#include "ShaderStorageBuffer.h"
#include "Texture.h"
#include "ErrorHandling.h"
#include "VizEngine/Log.h"

#include <glad/glad.h>

namespace VizEngine
{
	Framebuffer::Framebuffer(int width, int height)
		: m_Width(width), m_Height(height)
	{
		// Generate framebuffer object. Unlike glGenFramebuffers(), it exists before the first Bind(),
		// so it can get a name at once (Chapter 54)
		glCreateFramebuffers(1, &m_fbo);
		VP_CORE_INFO("Framebuffer created: ID={}, Size={}x{}", m_fbo, m_Width, m_Height);
	}

	Framebuffer::~Framebuffer()
	{
		if (m_fbo != 0)
		{
			VP_CORE_INFO("Framebuffer destroyed: ID={}", m_fbo);
			glDeleteFramebuffers(1, &m_fbo);
			m_fbo = 0;
		}
	}

	Framebuffer::Framebuffer(Framebuffer&& other) noexcept
		: m_fbo(other.m_fbo)
		, m_Width(other.m_Width)
		, m_Height(other.m_Height)
	{
		// Move texture attachments
		for (int i = 0; i < 8; ++i)
		{
			m_ColorAttachments[i] = std::move(other.m_ColorAttachments[i]);
		}
		m_DepthAttachment = std::move(other.m_DepthAttachment);

		// Nullify moved-from object
		other.m_fbo = 0;
		other.m_Width = 0;
		other.m_Height = 0;
	}

	Framebuffer& Framebuffer::operator=(Framebuffer&& other) noexcept
	{
		if (this != &other)
		{
			// Delete current FBO
			if (m_fbo != 0)
			{
				glDeleteFramebuffers(1, &m_fbo);
			}

			// Move data
			m_fbo = other.m_fbo;
			m_Width = other.m_Width;
			m_Height = other.m_Height;

			// Move texture attachments
			for (int i = 0; i < 8; ++i)
			{
				m_ColorAttachments[i] = std::move(other.m_ColorAttachments[i]);
			}
			m_DepthAttachment = std::move(other.m_DepthAttachment);

			// Nullify moved-from object
			other.m_fbo = 0;
			other.m_Width = 0;
			other.m_Height = 0;
		}
		return *this;
	}

	void Framebuffer::SetName(const std::string& name)
	{
		ErrorHandling::SetLabel(GL_FRAMEBUFFER, m_fbo, name);
	}

	void Framebuffer::Bind() const
	{
		glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
		// Set viewport to match framebuffer size
		glViewport(0, 0, m_Width, m_Height);
	}

	void Framebuffer::Unbind() const
	{
		// Bind default framebuffer (the screen)
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
	}

	void Framebuffer::AttachColorTexture(std::shared_ptr<Texture> texture, int slot)
	{
		// Mistakes of the caller (Chapter 54)
		VP_CORE_ASSERT(slot >= 0 && slot < 8, "A framebuffer has the color slots 0 to 7");
		VP_CORE_ASSERT(texture, "No color texture to attach");

		// Verify texture dimensions match framebuffer
		if (texture->GetWidth() != m_Width || texture->GetHeight() != m_Height)
		{
			VP_CORE_WARN("Framebuffer: Texture dimensions ({}x{}) don't match framebuffer ({}x{})",
				texture->GetWidth(), texture->GetHeight(), m_Width, m_Height);
		}

		// Bind framebuffer and attach texture
		Bind();
		glFramebufferTexture2D(
			GL_FRAMEBUFFER,
			GL_COLOR_ATTACHMENT0 + slot,
			GL_TEXTURE_2D,
			texture->GetID(),
			0  // mipmap level
		);

		// Store reference to keep texture alive
		m_ColorAttachments[slot] = texture;

		VP_CORE_INFO("Framebuffer {}: Attached color texture {} to slot {}", m_fbo, texture->GetID(), slot);
	}

	void Framebuffer::AttachDepthTexture(std::shared_ptr<Texture> texture)
	{
		VP_CORE_ASSERT(texture, "No depth texture to attach");

		// Verify texture dimensions match framebuffer
		if (texture->GetWidth() != m_Width || texture->GetHeight() != m_Height)
		{
			VP_CORE_WARN("Framebuffer: Depth texture dimensions ({}x{}) don't match framebuffer ({}x{})",
				texture->GetWidth(), texture->GetHeight(), m_Width, m_Height);
		}

		// Bind framebuffer and attach depth texture
		Bind();
		glFramebufferTexture2D(
			GL_FRAMEBUFFER,
			GL_DEPTH_ATTACHMENT,
			GL_TEXTURE_2D,
			texture->GetID(),
			0  // mipmap level
		);

		// Store reference
		m_DepthAttachment = texture;

		VP_CORE_INFO("Framebuffer {}: Attached depth texture {}", m_fbo, texture->GetID());
	}

	void Framebuffer::AttachDepthStencilTexture(std::shared_ptr<Texture> texture)
	{
		VP_CORE_ASSERT(texture, "No depth-stencil texture to attach");

		if (texture->GetWidth() != m_Width || texture->GetHeight() != m_Height)
		{
			VP_CORE_WARN("Framebuffer: Depth-stencil texture dimensions ({}x{}) don't match framebuffer ({}x{})",
				texture->GetWidth(), texture->GetHeight(), m_Width, m_Height);
		}

		Bind();
		glFramebufferTexture2D(
			GL_FRAMEBUFFER,
			GL_DEPTH_STENCIL_ATTACHMENT,
			GL_TEXTURE_2D,
			texture->GetID(),
			0
		);

		m_DepthAttachment = texture;

		VP_CORE_INFO("Framebuffer {}: Attached depth-stencil texture {}", m_fbo, texture->GetID());
	}

	void Framebuffer::SetDrawBuffers(int attachmentCount)
	{
		VP_CORE_ASSERT(attachmentCount >= 1 && attachmentCount <= 8, "A framebuffer draws into 1 to 8 textures");

		GLenum attachments[8] = {
			GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1,
			GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3,
			GL_COLOR_ATTACHMENT4, GL_COLOR_ATTACHMENT5,
			GL_COLOR_ATTACHMENT6, GL_COLOR_ATTACHMENT7
		};

		Bind();
		glDrawBuffers(attachmentCount, attachments);

		VP_CORE_INFO("Framebuffer {}: Set {} draw buffers", m_fbo, attachmentCount);
	}

	bool Framebuffer::IsComplete() const
	{
		// Temporarily bind framebuffer to check status
		// Save current binding to restore later (avoid side effects)
		GLint previousFBO = 0;
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFBO);

		glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
		GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);

		// Restore previous binding
		glBindFramebuffer(GL_FRAMEBUFFER, previousFBO);

		if (status != GL_FRAMEBUFFER_COMPLETE)
		{
			const char* errorMsg = "Unknown error";
			switch (status)
			{
			case GL_FRAMEBUFFER_UNDEFINED:
				errorMsg = "Framebuffer undefined (target is default framebuffer)";
				break;
			case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT:
				errorMsg = "Incomplete attachment (texture parameters invalid)";
				break;
			case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT:
				errorMsg = "Missing attachment (no color or depth attached)";
				break;
			case GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER:
				errorMsg = "Incomplete draw buffer";
				break;
			case GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER:
				errorMsg = "Incomplete read buffer";
				break;
			case GL_FRAMEBUFFER_UNSUPPORTED:
				errorMsg = "Framebuffer format combination not supported";
				break;
			case GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE:
				errorMsg = "Incomplete multisample (attachment sample counts don't match)";
				break;
			case GL_FRAMEBUFFER_INCOMPLETE_LAYER_TARGETS:
				errorMsg = "Incomplete layer targets";
				break;
			}

			VP_CORE_ERROR("Framebuffer {}: Not complete - {}", m_fbo, errorMsg);
			return false;
		}

		return true;
	}

	void Framebuffer::CopyNumbers(int x, int y, int width, int height, ShaderStorageBuffer& buffer) const
	{
		buffer.Reserve(static_cast<size_t>(width) * height * sizeof(GLuint));
		glBindFramebuffer(GL_READ_FRAMEBUFFER, m_fbo);
		// With a buffer here, glReadPixels() writes into it, and the program does not wait
		glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer.GetID());
		glReadPixels(x, y, width, height, GL_RED_INTEGER, GL_UNSIGNED_INT, nullptr);
		glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
	}
}
