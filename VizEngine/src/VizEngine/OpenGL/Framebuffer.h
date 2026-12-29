// VizEngine/src/VizEngine/OpenGL/Framebuffer.h
// Chapter 27: Framebuffers — RAII FBO wrapper for off-screen rendering and texture attachment.
// Chapter 32: Depth and Stencil Testing — AttachDepthStencilTexture added.
// Chapter 47: Deferred Rendering — SetDrawBuffers added for multiple color attachments.
// Chapter 54: Debug and Release Builds — SetName added.
// Chapter 71: Selecting in the Viewport — CopyNumbers added.

#pragma once

#include <memory>
#include <string>
#include "VizEngine/Core.h"

namespace VizEngine
{
	class ShaderStorageBuffer;
	class Texture;

	/**
	 * RAII wrapper for OpenGL framebuffer objects.
	 * Allows rendering to textures instead of the default framebuffer (screen).
	 */
	class VizEngine_API Framebuffer
	{
	public:
		/**
		 * Create a framebuffer with the specified dimensions.
		 * Note: Framebuffer is incomplete until attachments are added.
		 * @param width Width in pixels
		 * @param height Height in pixels
		 */
		Framebuffer(int width, int height);

		/**
		 * Destructor. Deletes the OpenGL framebuffer object.
		 */
		~Framebuffer();

		// Non-copyable
		Framebuffer(const Framebuffer&) = delete;
		Framebuffer& operator=(const Framebuffer&) = delete;

		// Movable (allows storing in std::vector and returning from functions)
		Framebuffer(Framebuffer&& other) noexcept;
		Framebuffer& operator=(Framebuffer&& other) noexcept;

		/**
		 * The name that tools such as RenderDoc show (Chapter 54).
		 */
		void SetName(const std::string& name);

		/**
		 * Bind this framebuffer for rendering.
		 * Subsequent draw calls will render to this framebuffer's attachments.
		 */
		void Bind() const;

		/**
		 * Unbind this framebuffer and return to the default framebuffer.
		 */
		void Unbind() const;

		/**
		 * Attach a color texture to a specific color attachment slot.
		 * @param texture The texture to attach (must match framebuffer dimensions)
		 * @param slot Attachment slot (0 for GL_COLOR_ATTACHMENT0, etc.)
		 */
		void AttachColorTexture(std::shared_ptr<Texture> texture, int slot = 0);

		/**
		 * Attach a depth texture.
		 * @param texture The depth texture to attach (format must be GL_DEPTH_COMPONENT*)
		 */
		void AttachDepthTexture(std::shared_ptr<Texture> texture);

		/**
		 * Attach a combined depth-stencil texture (Chapter 32).
		 * @param texture The texture to attach (format must be GL_DEPTH24_STENCIL8 or GL_DEPTH32F_STENCIL8)
		 */
		void AttachDepthStencilTexture(std::shared_ptr<Texture> texture);

		/**
		 * Check if the framebuffer is complete and ready for rendering.
		 * Call this after adding all attachments.
		 * @return true if complete, false otherwise
		 */
		bool IsComplete() const;

		/**
		 * Configure which color attachments are active for rendering (MRT).
		 * Must be called after attaching multiple color textures.
		 * @param attachmentCount Number of color attachments to enable (1-8)
		 */
		void SetDrawBuffers(int attachmentCount);

		/**
		 * Copy pixels of the first color texture, which has whole numbers, into a buffer (Chapter 71).
		 * The GPU does it when it gets there. ShaderStorageBuffer::Read() waits for that, so call it a frame later.
		 */
		void CopyNumbers(int x, int y, int width, int height, ShaderStorageBuffer& buffer) const;

		/**
		 * Get the width of the framebuffer.
		 */
		int GetWidth() const { return m_Width; }

		/**
		 * Get the height of the framebuffer.
		 */
		int GetHeight() const { return m_Height; }

		/**
		 * Get the OpenGL framebuffer ID.
		 */
		unsigned int GetID() const { return m_fbo; }

	private:
		unsigned int m_fbo = 0;
		int m_Width = 0;
		int m_Height = 0;

		// Store references to attached textures to keep them alive
		std::shared_ptr<Texture> m_ColorAttachments[8];  // Slots 0-7; only slot 0 is drawn to until glDrawBuffers selects more
		std::shared_ptr<Texture> m_DepthAttachment;
	};
}
